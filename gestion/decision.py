"""Mission 1 - Règles de mise en marche et d'arrêt des prises.

Principe : le surplus de production est un « budget » de puissance.
On parcourt les appareils par ordre de priorité (1 = le plus prioritaire) et on
allume chaque appareil dont la puissance tient encore dans le budget restant.
Les autres sont éteints.

La marge de sécurité (MARGE_W par défaut) peut être ajustée dynamiquement
selon les prévisions météo OpenWeather.
"""

MARGE_W = 100  # marge de sécurité par défaut pour éviter d'acheter au réseau


def decider(surplus_w: float, objets: list[dict], marge_w: float = MARGE_W) -> list[tuple[str, str]]:
    """Renvoie la liste des actions à effectuer.

    objets : liste de dict avec les clés identifiant, puissance_w, priorite, etat.
    marge_w : marge de sécurité en watts (ajustable par la météo).
    Résultat : liste de (identifiant, "allumer" ou "eteindre"), uniquement pour
    les prises dont l'état doit changer.
    """
    budget = surplus_w - marge_w
    actions = []
    pilotables = [o for o in objets if o.get("priorite") is not None and o.get("puissance_w")]
    for objet in sorted(pilotables, key=lambda o: o["priorite"]):
        doit_etre_allume = objet["puissance_w"] <= budget
        if doit_etre_allume:
            budget -= objet["puissance_w"]
        if doit_etre_allume and not objet["etat"]:
            actions.append((objet["identifiant"], "allumer"))
        elif not doit_etre_allume and objet["etat"]:
            actions.append((objet["identifiant"], "eteindre"))
    return actions


if __name__ == "__main__":
    # Test rapide : python gestion/decision.py
    appareils = [
        {"identifiant": "esp1",    "puissance_w": 100, "priorite": 1, "etat": False},
        {"identifiant": "shelly1", "puissance_w": 200, "priorite": 2, "etat": False},
        {"identifiant": "shelly2", "puissance_w": 100, "priorite": 3, "etat": True},
        {"identifiant": "meross1", "puissance_w": 300, "priorite": 4, "etat": True},
        {"identifiant": "emylo1",  "puissance_w": 200, "priorite": 5, "etat": False},
    ]
    for marge in (50, 100, 150):
        print(f"--- Marge {marge} W ---")
        for surplus in (-200, 200, 500, 1000):
            print(f"  surplus {surplus:>5} W ->", decider(surplus, appareils, marge_w=marge))
