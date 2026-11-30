# syntax=docker/dockerfile:1

# --- Stage 1: Build C++20 Algorithmic Engine ---
FROM gcc:14 AS engine-builder
RUN apt-get update && apt-get install -y --no-install-recommends cmake ninja-build && rm -rf /var/lib/apt/lists/*
WORKDIR /build/engine
COPY engine/CMakeLists.txt ./
COPY engine/include ./include
COPY engine/src ./src
COPY engine/tests ./tests
RUN cmake -G Ninja -S . -B /build/out -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_EXE_LINKER_FLAGS="-static-libgcc -static-libstdc++" \
    && cmake --build /build/out --target greedybreaker_cli

# --- Stage 2: Build React 19 + TypeScript Frontend ---
FROM node:22-bookworm-slim AS frontend-builder
WORKDIR /build/frontend
COPY frontend/package.json frontend/package-lock.json ./
RUN npm ci
COPY frontend/index.html frontend/tsconfig*.json frontend/vite.config.ts ./
COPY frontend/public ./public
COPY frontend/src ./src
RUN npm run build

# --- Stage 3: Package Spring Boot Backend with Bundled SPA Assets ---
FROM maven:3.9-eclipse-temurin-21 AS backend-builder
WORKDIR /build/backend
COPY backend/pom.xml backend/mvnw ./
COPY backend/.mvn ./.mvn
RUN chmod +x ./mvnw
COPY backend/src ./src
COPY --from=frontend-builder /build/frontend/dist ./src/main/resources/static
RUN ./mvnw -B -DskipTests package

# --- Stage 4: Minimal Runtime Image (Non-Root User) ---
FROM eclipse-temurin:21-jre
RUN groupadd -r -g 1001 greedybreaker \
    && useradd -r -u 1001 -g greedybreaker -d /app -s /usr/sbin/nologin greedybreaker \
    && mkdir -p /app/bin /app/data \
    && chown -R greedybreaker:greedybreaker /app

WORKDIR /app
COPY --from=engine-builder --chown=greedybreaker:greedybreaker /build/out/bin/greedybreaker_cli /app/bin/greedybreaker_cli
COPY --from=backend-builder --chown=greedybreaker:greedybreaker /build/backend/target/greedybreaker-backend-2.0.0.jar /app/app.jar
COPY --chown=greedybreaker:greedybreaker data /app/reference-data
RUN chmod 755 /app/bin/greedybreaker_cli

ENV GREEDYBREAKER_ENGINE_PATH=/app/bin/greedybreaker_cli \
    SERVER_PORT=8080

USER greedybreaker
EXPOSE 8080

HEALTHCHECK --interval=10s --timeout=3s --start-period=20s --retries=5 \
    CMD curl -sf http://127.0.0.1:8080/api/v1/health || exit 1

ENTRYPOINT ["java", "-jar", "/app/app.jar"]
