FROM python:3.12-slim

WORKDIR /app

COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY app.py db.py ./
COPY templates/ ./templates/

ENV FLASK_HOST=0.0.0.0
ENV FLASK_PORT=5000
ENV DATABASE_PATH=/data/sensors.db
ENV API_KEY=keyesp32

EXPOSE 5000

CMD ["python", "app.py"]
