ARG ENGINE=iot-next-local
FROM ${ENGINE}
USER root
RUN apt-get update && apt-get install -y --no-install-recommends python3-fastapi python3-yaml python3-uvicorn python3-websockets && rm -rf /var/lib/apt/lists/*
COPY iotlab iotlab/
COPY scenarios scenarios/
RUN install -d -o nobody /data
ENV IOT_DB=/data/runs.sqlite
USER nobody
CMD ["python3","-m","uvicorn","iotlab.api:app","--host","0.0.0.0","--port","8000"]
