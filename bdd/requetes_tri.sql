-- ============================================================================
-- Mission 1 - Requêtes SQL de tri et d'analyse des données (base sae503)
-- Compatible MariaDB / phpMyAdmin / HeidiSQL
-- ============================================================================

USE sae503;

-- 1. TRI PAR HEURE : production, consommation et surplus moyens de l'onduleur
SELECT
    DATE_FORMAT(m.horodatage, '%Y-%m-%d %H:00') AS tranche_horaire,
    ROUND(AVG(CASE WHEN m.type_mesure = 'production'   THEN m.valeur END), 1) AS production_moy_w,
    ROUND(AVG(CASE WHEN m.type_mesure = 'consommation' THEN m.valeur END), 1) AS consommation_moy_w,
    ROUND(AVG(CASE WHEN m.type_mesure = 'surplus'      THEN m.valeur END), 1) AS surplus_moy_w,
    COUNT(*) AS nb_mesures
FROM mesure m
JOIN objet o ON o.id_objet = m.id_objet
WHERE o.type = 'onduleur'
GROUP BY DATE_FORMAT(m.horodatage, '%Y-%m-%d %H:00')
ORDER BY tranche_horaire DESC;

-- 2. TRI PAR JOUR : bilan journalier de la production solaire et du surplus
SELECT
    DATE(m.horodatage) AS jour,
    ROUND(AVG(CASE WHEN m.type_mesure = 'production'   THEN m.valeur END), 1) AS production_moy_w,
    ROUND(MAX(CASE WHEN m.type_mesure = 'production'   THEN m.valeur END), 1) AS pic_production_w,
    ROUND(AVG(CASE WHEN m.type_mesure = 'consommation' THEN m.valeur END), 1) AS consommation_moy_w,
    ROUND(AVG(CASE WHEN m.type_mesure = 'surplus'      THEN m.valeur END), 1) AS surplus_moy_w,
    ROUND(MAX(CASE WHEN m.type_mesure = 'surplus'      THEN m.valeur END), 1) AS pic_surplus_w
FROM mesure m
JOIN objet o ON o.id_objet = m.id_objet
WHERE o.type = 'onduleur'
GROUP BY DATE(m.horodatage)
ORDER BY jour DESC;

-- 3. TRI PAR OBJET (par priorité) : puissance moyenne et taux d'allumage (%)
SELECT
    o.priorite,
    o.identifiant,
    o.nom,
    o.type,
    o.puissance_w AS puissance_nominale_w,
    ROUND(AVG(CASE WHEN m.type_mesure = 'puissance' THEN m.valeur END), 1) AS puissance_moy_w,
    ROUND(AVG(CASE WHEN m.type_mesure = 'etat'      THEN m.valeur END) * 100, 1) AS taux_allumage_pct,
    COUNT(m.id_mesure) AS nb_mesures
FROM objet o
LEFT JOIN mesure m ON m.id_objet = o.id_objet
WHERE o.type <> 'onduleur'
  AND o.actif = 1
GROUP BY o.id_objet, o.priorite, o.identifiant, o.nom, o.type, o.puissance_w
ORDER BY o.priorite ASC;

-- 4. TRI PAR OBJET (du plus consommateur au moins consommateur)
SELECT
    o.identifiant,
    o.nom,
    ROUND(AVG(m.valeur), 1) AS puissance_moy_w,
    ROUND(MAX(m.valeur), 1) AS puissance_max_w,
    COUNT(m.id_mesure) AS nb_releves
FROM mesure m
JOIN objet o ON o.id_objet = m.id_objet
WHERE m.type_mesure = 'puissance'
GROUP BY o.id_objet, o.identifiant, o.nom
ORDER BY puissance_moy_w DESC;

-- 5. DERNIÈRES MESURES DE L'ONDULEUR (pratique en MODE_DEMO)
SELECT
    m.horodatage,
    m.type_mesure,
    m.valeur
FROM mesure m
JOIN objet o ON o.id_objet = m.id_objet
WHERE o.type = 'onduleur'
ORDER BY m.horodatage DESC, m.id_mesure DESC
LIMIT 30;

-- ============================================================================
-- BONUS MISSION 3 (GRAFANA - pour Véronica)
-- À copier dans les panneaux Grafana (format Time Series) :
--
-- [Panneau 1 : Courbes Production / Consommation / Surplus]
-- SELECT
--     UNIX_TIMESTAMP(m.horodatage) AS time_sec,
--     m.valeur AS value,
--     m.type_mesure AS metric
-- FROM mesure m
-- JOIN objet o ON o.id_objet = m.id_objet
-- WHERE $__timeFilter(m.horodatage)
--   AND o.type = 'onduleur'
-- ORDER BY m.horodatage ASC;
--
-- [Panneau 2 : État ON/OFF des prises (0 ou 1)]
-- SELECT
--     UNIX_TIMESTAMP(m.horodatage) AS time_sec,
--     m.valeur AS value,
--     o.nom AS metric
-- FROM mesure m
-- JOIN objet o ON o.id_objet = m.id_objet
-- WHERE $__timeFilter(m.horodatage)
--   AND m.type_mesure = 'etat'
-- ORDER BY m.horodatage ASC;
-- ============================================================================
