# Mission 3 - Conteneur du script de gestion (mission 1)
# Construit depuis la racine du depot : docker compose build gestion
FROM python:3.12-slim

WORKDIR /app
ENV PYTHONUNBUFFERED=1 TZ=Europe/Paris

COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY gestion/ gestion/
COPY prises/ prises/

CMD ["python", "gestion/main.py"]
