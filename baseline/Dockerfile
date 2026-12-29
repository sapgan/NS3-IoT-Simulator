FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends g++ pkg-config libns3-dev libgsl-dev libssl-dev python3-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
RUN apt-get update && apt-get install -y --no-install-recommends cmake make && rm -rf /var/lib/apt/lists/*
COPY src/applications/model/blockchain.* src/applications/model/
COPY baseline baseline/
RUN cmake -S baseline -B build && cmake --build build -j2 && cmake --install build
RUN install -d -o nobody build/Testing
ENV PYTHONDONTWRITEBYTECODE=1
USER nobody
CMD ["sh", "baseline/test.sh"]
