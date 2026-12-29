FROM debian:bookworm-slim
RUN apt-get update && apt-get install -y --no-install-recommends g++ pkg-config libns3-dev libgsl-dev libssl-dev python3-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY main.cc auth.h test.sh ./
RUN g++ -std=c++17 -Wall -Wextra main.cc -o /usr/local/bin/iot -lns3-internet -lns3-point-to-point -lns3-network -lns3-core -lcrypto
USER nobody
CMD ["sh", "test.sh"]
