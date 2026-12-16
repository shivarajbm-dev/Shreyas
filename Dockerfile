# Hostel Connect — C backend (Mongoose + SQLite) served as a web app.
# Build the server with GCC/Make, then run it from the project root so the
# static "frontend/" directory resolves at runtime.

FROM gcc:13

# SQLite development headers + library (backend links -lsqlite3).
RUN apt-get update \
    && apt-get install -y --no-install-recommends libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

# Copy the whole repo (backend/, frontend/, etc.).
COPY . .

# Build the C server binary -> produces backend/server
RUN cd backend && make

# Directory for the SQLite database file.
RUN mkdir -p /data
ENV DB_PATH=/data/hostel.db

# Render injects PORT at runtime; the server reads it (default 8000 locally).
# EXPOSE is documentary only.
EXPOSE 8000

# Run from the project root so the relative "frontend/" path resolves.
# The server reads PORT and DB_PATH from the environment.
CMD ["sh", "-c", "cd /app && ./backend/server"]
