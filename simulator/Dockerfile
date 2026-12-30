FROM debian:forky-slim
RUN apt-get update && apt-get install -y --no-install-recommends g++ cmake make libns3-dev=3.48-1 libssl-dev python3 && rm -rf /var/lib/apt/lists/*
WORKDIR /src

COPY src/applications/model/blockchain.* src/applications/model/
COPY simulator simulator/
RUN cmake -S simulator -B build && cmake --build build -j2 && cmake --install build
RUN install -d -o nobody build/Testing
ENV PYTHONDONTWRITEBYTECODE=1
USER nobody
CMD ["sh", "simulator/test.sh"]
