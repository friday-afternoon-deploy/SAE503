"""Mission 1 - Validation de la règle de décision sur les 24 h de l'onduleur virtuel.

Teste gestion/decision.py avec les vraies valeurs renvoyées par lecture.php :
  1. Jeu de puissances "maison réelle" (donnees_test.sql)
  2. Jeu de puissances "maquette démo" (calibré sur le surplus max de 1 000 W)
"""

import copy
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import decision  # noqa: E402
import onduleur  # noqa: E402

PROFIL_MAISON_REELLE = [
    {"identifiant": "esp1",    "puissance_w": 1700, "priorite": 1, "etat": False},
    {"identifiant": "shelly1", "puissance_w": 1500, "priorite": 2, "etat": False},
    {"identifiant": "shelly2", "puissance_w": 1200, "priorite": 3, "etat": False},
    {"identifiant": "meross1", "puissance_w": 2300, "priorite": 4, "etat": False},
    {"identifiant": "emylo1",  "puissance_w":  800, "priorite": 5, "etat": False},
]

PROFIL_MAQUETTE_DEMO = [
    {"identifiant": "esp1",    "puissance_w": 100, "priorite": 1, "etat": False},
    {"identifiant": "shelly1", "puissance_w": 200, "priorite": 2, "etat": False},
    {"identifiant": "shelly2", "puissance_w": 100, "priorite": 3, "etat": False},
    {"identifiant": "meross1", "puissance_w": 300, "priorite": 4, "etat": False},
    {"identifiant": "emylo1",  "puissance_w": 200, "priorite": 5, "etat": False},
]


def simuler_24h(titre: str, lectures: dict[int, dict], objets_init: list[dict]):
    print(f"\n================ {titre} ================")
    print(f"{'Heure':<6} {'Prod':>6} {'Conso':>6} {'Surplus':>8} {'Budget':>7} | {'Allumées':<36} | Actions")
    print("-" * 105)

    objets = copy.deepcopy(objets_init)
    for heure in range(24):
        mesure = lectures[heure]
        surplus = mesure["surplus"]
        budget = max(0.0, surplus - decision.MARGE_W)

        actions = decision.decider(surplus, objets)
        for identifiant, action in actions:
            for o in objets:
                if o["identifiant"] == identifiant:
                    o["etat"] = (action == "allumer")

        allumees = [o["identifiant"] for o in objets if o["etat"]]
        txt_allumees = ", ".join(allumees) if allumees else "-"
        txt_actions = ", ".join(f"{act}:{id_}" for id_, act in actions) if actions else "-"

        print(
            f"{heure:02d}h    {mesure['production']:>6.0f} {mesure['consommation']:>6.0f} "
            f"{surplus:>8.0f} {budget:>7.0f} | {txt_allumees:<36} | {txt_actions}"
        )


if __name__ == "__main__":
    print("Lecture des 24 heures sur l'onduleur virtuel...")
    lectures_24h = {}
    for h in range(24):
        val = onduleur.lire(h)
        if val is None:
            print(f"Erreur de lecture à {h:02d}h, arrêt.")
            sys.exit(1)
        lectures_24h[h] = val

    simuler_24h("1. Profil maison réelle (donnees_test.sql)", lectures_24h, PROFIL_MAISON_REELLE)
    simuler_24h("2. Profil maquette démo (calibré sur 1000 W max)", lectures_24h, PROFIL_MAQUETTE_DEMO)
