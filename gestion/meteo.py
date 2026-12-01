"""Mission 1 - Prévisions météo via l'API OpenWeather.

Récupère la couverture nuageuse prévue dans les prochaines heures pour anticiper
la stabilité de la production solaire et ajuster la marge de sécurité de decision.py.
Si la clé API est absente ou si le réseau est coupé, renvoie None sans bloquer le script.
"""

import logging
import os
from pathlib import Path

import requests
from dotenv import load_dotenv

URL = "https://api.openweathermap.org/data/2.5/forecast"
DELAI_S = 5
VILLE_DEFAUT = "Montbeliard,FR"

MARGE_SOLEIL_W = 50
MARGE_STANDARD_W = 100
MARGE_NUAGEUX_W = 150


def lire_prevision(ville: str | None = None) -> dict | None:
    """Renvoie la prévision à +3 h : {"ville", "date", "nuages_pct", "temp_c", "description"} ou None."""
    cle = os.getenv("OPENWEATHER_KEY", "").strip()
    if not cle or cle == "a_remplacer":
        logging.info("Météo désactivée : OPENWEATHER_KEY non configurée dans .env")
        return None

    ville_cible = ville or os.getenv("METEO_VILLE", VILLE_DEFAUT)
    params = {
        "q": ville_cible,
        "cnt": 1,          # prochaine tranche de prévision (+3 h)
        "units": "metric",
        "lang": "fr",
        "appid": cle,
    }
    try:
        reponse = requests.get(URL, params=params, timeout=DELAI_S)
        reponse.raise_for_status()
        donnees = reponse.json()
        tranche = donnees["list"][0]
        return {
            "ville": donnees.get("city", {}).get("name", ville_cible),
            "date": tranche["dt_txt"],
            "nuages_pct": int(tranche["clouds"]["all"]),
            "temp_c": float(tranche["main"]["temp"]),
            "description": tranche["weather"][0]["description"],
        }
    except requests.HTTPError as e:
        code = e.response.status_code if e.response is not None else "?"
        logging.warning("Prévision météo indisponible (HTTP %s) : mode standard conservé", code)
        return None
    except (requests.RequestException, KeyError, IndexError, ValueError) as e:
        logging.warning("Prévision météo indisponible (%s) : mode standard conservé", type(e).__name__)
        return None


def marge_conseillee(prevision: dict | None) -> int:
    """Calcule la marge de sécurité (en W) selon la couverture nuageuse prévue."""
    if prevision is None:
        return MARGE_STANDARD_W
    nuages = prevision["nuages_pct"]
    if nuages >= 75:
        return MARGE_NUAGEUX_W
    if nuages <= 25:
        return MARGE_SOLEIL_W
    return MARGE_STANDARD_W


if __name__ == "__main__":
    load_dotenv(Path(__file__).resolve().parent.parent / ".env")
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    prev = lire_prevision()
    print("Prévision :", prev)
    print("Marge conseillée :", marge_conseillee(prev), "W")
