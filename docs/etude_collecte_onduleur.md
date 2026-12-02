# Étude technique — Collecte des données de l'onduleur photovoltaïque (Mission 1)

## 1. Rôle de l'onduleur dans le système « freeSun »

Dans une installation photovoltaïque en autoconsommation (comme les gammes **Sofar Solar 1100TL–3300TL-G3** ou hybride **HYD 3000–6000-ES**), l'onduleur remplit deux fonctions essentielles :

1. **Conversion électrique :** il transforme le courant continu (DC) produit par les panneaux solaires en courant alternatif monophasé 230 V / 50 Hz (AC) injecté dans le tableau électrique du logement.
2. **Métrologie énergétique :** associé à une pince ampèremétrique (capteur de courant **CT**) placée sur l'arrivée principale du réseau public (Enedis), il mesure en permanence trois grandeurs indispensables au pilotage Smart Grid :
   - la **puissance produite** par les panneaux solaires (`PV Generation Power`) ;
   - la **puissance consommée** par le foyer (`Load Power`) ;
   - le **bilan au point de raccordement réseau** (`Grid Point Power`) : positif en cas de surplus injecté vers Enedis, négatif en cas de soutirage (achat d'électricité).

Pour exploiter ces données dans notre système de gestion (`gestion/main.py`), trois architectures de collecte ont été étudiées.

---

## 2. Solution 1 : Collecte locale filaire via bus RS485 / Modbus-RTU

### Architecture matérielle et protocolaire
La majorité des onduleurs solaires du marché intègrent un port série différentiel **RS485** (bornes `A / RS485+` et `B / RS485-`, paire torsadée blindée jusqu'à 1 000 m, tension différentielle entre -7 V et +12 V).

- **Paramètres de liaison :** `9600 bauds`, 8 bits de données, sans parité, 1 bit de stop (`8N1`), fonctionnement en **half-duplex**.
- **Interface matérielle :** un microcontrôleur (**ESP8266**) équipé d'un module transmetteur **MAX485** (pilote les broches `RE` *Receiver Enable* et `DE` *Data Enable* via une broche GPIO, et communique en UART via `SoftwareSerial` sur GPIO13/GPIO15) lit l'onduleur et publie les valeurs en Wi-Fi sur le broker **MQTT** du Raspberry Pi.
- **Protocole applicatif :** **Modbus-RTU** (l'onduleur est esclave à l'adresse `0x01`, le microcontrôleur est maître).

### Trame d'interrogation et registres clés (Sofar Solar)
Pour lire un registre d'entrée (code fonction `0x03`), le maître envoie une trame de **8 octets** terminée par un contrôle d'intégrité **CRC16** (polynôme `0xA001`) :

    [Adresse: 0x01] [Fonction: 0x03] [Reg Hi: 0x02] [Reg Lo] [Nb Reg Hi: 0x00] [Nb Reg Lo: 0x01] [CRC Lo] [CRC Hi]

| Adresse registre | Grandeur mesurée | Unité brute | Codage |
| :--- | :--- | :--- | :--- |
| `0x0212` | **Grid Point Power** (bilan réseau) | `0,01 kW` (10 W) | Entier signé 16 bits (`+` = export, `-` = import) |
| `0x0213` | **Load Power** (consommation maison) | `0,01 kW` (10 W) | Entier non signé 16 bits |
| `0x0214` | **Hybrid Inverter Power** | `0,01 kW` (10 W) | Entier signé 16 bits |
| `0x0215` | **PV Generation Power** (production solaire) | `0,01 kW` (10 W) | Entier non signé 16 bits |
| `0x0218`–`0x021B` | Énergie journalière (prod, export, import, conso) | `0,01 kWh` | Entier non signé 16 bits |
| `0x0250`–`0x0255` | Tension, courant et puissance DC (`PV1` et `PV2`) | `0,1 V` / `0,01 A` / `0,01 kW` | Entiers 16 bits |

### Bilan RS485 / Modbus-RTU
- **Avantages :** fonctionnement **100 % local** (aucune dépendance à Internet ou à un serveur externe), confidentialité totale des données énergétiques, lecture temps réel possible toutes les 1 à 5 secondes, protocole industriel standardisé.
- **Inconvénients :** nécessite un câblage physique sur le bornier de communication de l'onduleur (intervention à proximité d'équipements électriques), développement bas niveau (gestion du half-duplex `DE/RE`, calcul du CRC16, décodage binaire et complément à 2).

---

## 3. Solution 2 : Collecte Cloud via l'API REST SolarMAN

### Architecture et principe de fonctionnement
Les onduleurs Sofar Solar peuvent être équipés d'une **clé d'enregistrement Wi-Fi, GPRS ou Ethernet** qui pousse automatiquement les mesures de l'onduleur vers la plateforme cloud **SolarMAN** (`https://api.solarmanpv.com`).

Notre serveur de gestion peut alors récupérer ces données via une **API RESTful HTTPS** renvoyant du **JSON** :

1. **Authentification OAuth 2.0 :** envoi d'une requête `POST /account/v1.0/token` avec `appId`, `appSecret` et le mot de passe haché en SHA-256 pour obtenir un `access_token` (Bearer).
2. **Collecte temps réel :** envoi d'une requête `POST /device/v1.0/currentData` (par numéro de série `deviceSn`) ou `POST /station/v1.0/realTime` (par centrale `stationId`) avec l'en-tête HTTP `Authorization: bearer <access_token>`.
3. **Exploitation du JSON :** les mesures sont retournées dans un tableau `dataList` sous forme d'objets `{"key": ..., "value": ..., "unit": ..., "name": ...}` (notamment `DPi_t1` pour la puissance DC photovoltaïque, `E_Puse_t1` pour la consommation et `PG_Pt1` pour le bilan réseau).

### Bilan API Cloud SolarMAN
- **Avantages :** mise en place matérielle immédiate sans câblage RS485 (clé Wi-Fi plug-and-play), format JSON standard très simple à parser en Python (`requests`), accès distant aux historiques et alertes même hors du domicile.
- **Inconvénients :** **dépendance totale à Internet** et aux serveurs du constructeur (en cas de coupure réseau ou de panne cloud, le pilotage local est aveugle), latence de mise à jour (rafraîchissement cloud généralement toutes les 5 minutes, donc pas de temps réel à la seconde), gestion de tokens OAuth 2.0 et hébergement des données chez un tiers.

---

## 4. Solution 3 : L'onduleur virtuel de la SAE (`lecture.php`)

### Principe et intérêt pour le projet
Pour permettre le développement et la démonstration en salle sans panneaux solaires physiques ni câblage haute tension, un serveur web de simulation est utilisé :

    GET http://digichrone.hd.free.fr/sae503/lecture.php?heure=<0..23>

- **Compatibilité de format :** ce serveur imite fidèlement la structure JSON de l'API **SolarMAN** (`dataList` contenant les clés `DPi_t1`, `E_Puse_t1` et `PG_Pt1`). Notre module `gestion/onduleur.py` est donc directement transposable vers une vraie API SolarMAN.
- **Profil simulé :** il reproduit une courbe solaire journalière complète (production nulle la nuit, montée progressive à partir de 09h, pic de production à 2 000 W à 14h, surplus maximal de 1 000 W à 15h, puis décroissance jusqu'à 21h).
- **Limites identifiées :** requête en HTTP non chiffré sans authentification (acceptable uniquement en maquette pédagogique) et surplus plafonné à 1 000 W (ce qui a nécessité d'adapter les puissances nominales des prises de démonstration dans la table `objet`).

---

## 5. Synthèse comparative et choix d'architecture « freeSun »

| Critère | Bus RS485 / Modbus-RTU | API Cloud SolarMAN | Onduleur virtuel (SAE) |
| :--- | :--- | :--- | :--- |
| **Connectivité requise** | Réseau local uniquement (filaire + Wi-Fi/MQTT) | Accès Internet obligatoire | Accès réseau vers le serveur de simulation |
| **Protocole / Format** | Série RS485 (9600 bauds) / Trames binaires Modbus | HTTPS / REST / JSON | HTTP / REST / JSON (format SolarMAN) |
| **Latence / Réactivité** | Temps réel (1 à 5 s) | Différé (env. 5 min entre deux remontées cloud) | À la demande (cycle de 15 min, ou 10 s en démo) |
| **Sécurité & Confidentialité** | Très élevée (aucune donnée ne sort du logement) | Moyenne (OAuth2, mais données sur cloud tiers) | Aucune (maquette pédagogique uniquement) |
| **Complexité technique** | Élevée (câblage, MAX485, CRC16, registres) | Moyenne (OAuth2, parsing JSON) | Faible (simple requête GET + parsing JSON) |

### Conclusion pour l'architecture « freeSun »
Dans notre implémentation (`gestion/onduleur.py`), la collecte est isolée dans une fonction unique `lire(heure) -> dict` qui renvoie un format interne normalisé (`{"production", "consommation", "surplus"}`) à la boucle principale `main.py` :
- **Pour la maquette SAE 503 :** `onduleur.py` interroge le serveur virtuel au format JSON SolarMAN.
- **En déploiement commercial chez un client :** la solution recommandée par **freeSun** est la **collecte locale RS485/Modbus via ESP8266 + MQTT** afin de garantir le fonctionnement autonome du pilotage même en cas de coupure Internet, avec l'API SolarMAN en secours ou pour la consultation à distance.
