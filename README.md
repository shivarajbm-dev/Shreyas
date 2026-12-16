# Hostel Connect — Smart Hostel Complaint Management System

Hostel Connect is a web app for managing hostel complaints end to end. Students log
in to submit complaints (room number, category, description), view their complaints,
and track any complaint by its ID. Admins log in to a dashboard where they review
every complaint, search by ID, move each one through the workflow
**Pending → In progress → Resolved**, delete all resolved complaints, and watch the
live stats (Total / Pending / Resolved) update. The whole thing is one C program: a
single C binary (built with the embedded **Mongoose** HTTP library) serves the static
front end *and* a JSON REST API, with all data stored in **SQLite**. It is packaged
with **Docker** and deployed free on **Render**.

**Live demo:** <add your Render URL here>

---

## Tech Stack

| Layer | Technology |
|---|---|
| Front end | HTML5, CSS3, vanilla JavaScript (`fetch` for API calls) |
| Backend | C (C11) + Mongoose embedded HTTP server |
| Database | SQLite (`libsqlite3`, accessed from C) |
| Build | GCC + Make |
| Container | Docker |
| Hosting (live demo) | Render (free web service) |
| Source hosting | Git + GitHub |

---

## Features

**Student portal**
- Submit a complaint with a room number, a category (Water, Electrical, Wi-Fi,
  Cleaning, Other), and a description.
- View the full list of complaints; an empty list shows "No complaints yet" instead
  of a blank or error.
- Track any complaint by its ID (unknown IDs report "Complaint #X not found").
- New complaints start with status **Pending**; complaint IDs start at **1001**.

**Admin portal**
- Dashboard stats row: **Total**, **Pending**, **Resolved** counts.
- Table of all complaints, plus search by ID.
- Update a complaint's status through the workflow
  **Pending → In progress → Resolved** (only these three status values are accepted).
- Delete all **Resolved** complaints in one click.
- Admin-only actions (update status, delete resolved) require admin login.

---

## Demo credentials

| Role | Username | Password |
|---|---|---|
| Student | `student` | `student123` |
| Admin | `admin` | `admin123` |

> **Note:** These default credentials are **for demonstration purposes only** and are
> **not secure for production use**. A real deployment would replace them with proper
> user accounts and hashed passwords. Without changing any code you can override the
> defaults at deploy time by setting the `STUDENT_USER`, `STUDENT_PASS`, `ADMIN_USER`,
> and `ADMIN_PASS` environment variables (e.g. as secrets on Render); when they are
> unset, the demo defaults above apply so the demo still works out of the box.

---

## Run locally

**Prerequisites:** `gcc`, `make`, and the SQLite development library
(`libsqlite3-dev` on Debian/Ubuntu).

```bash
cd backend && make && cd ..
PORT=8000 ./backend/server
```

Then open <http://localhost:8000> in your browser. The server reads `PORT` from the
environment (default `8000`) and `DB_PATH` (default `hostel.db`). Run the server from
the **project root** so the `frontend/` directory resolves.

### Run with Docker

```bash
docker build -t hostel-connect .
docker run -p 8000:8000 hostel-connect
```

Then open <http://localhost:8000>.

---

## Deploy on Render

1. Push the repository to GitHub.
2. On Render: **New → Web Service → Build and deploy from a Dockerfile**.
3. Connect this GitHub repository.
4. Deploy. Render provides the `PORT` environment variable automatically, and the
   server reads it — no extra configuration is needed. (A `render.yaml` Blueprint is
   included for one-click setup.)
5. Open the generated `https://<name>.onrender.com` URL and run the full
   student → admin demo flow.

### A note on data persistence (free tier)

Render's free web service uses **ephemeral** storage: the SQLite database file is
reset whenever the service sleeps or redeploys. This is acceptable for the demo
because the server **re-seeds sample complaints on startup**, so reviewers always see
a populated app, never an empty one. For permanent storage you would attach a Render
persistent disk at `/data` (a paid feature) or move the data layer to a managed
database — both are out of scope for this demo.

---

## Project structure

```
Project/
├── backend/          C server: Mongoose HTTP + SQLite data layer + auth
│   ├── mongoose.c / mongoose.h   vendored single-file HTTP library
│   ├── main.c                    server startup + HTTP routing + handlers
│   ├── db.c / db.h               SQLite data layer
│   ├── auth.c / auth.h           login + admin token check
│   └── Makefile                  builds ./server
├── frontend/         static site (served by the C server)
│   ├── index.html                landing + Student/Admin login
│   ├── student.html              student portal
│   ├── admin.html                admin dashboard
│   ├── css/styles.css
│   └── js/                       api.js, student.js, admin.js
├── Dockerfile        build the C server and run it
├── render.yaml       Render Blueprint (free Docker web service)
└── README.md         this file
```

---

## API overview

All responses are JSON. Every `/api` route **except** `POST /api/login` requires an
`Authorization: Bearer <token>` header from a logged-in user; the two admin routes
(update status, delete resolved) additionally require an **admin** token. Requests
without a valid token are rejected with `401`. ("Who" below: *any* = any logged-in
user, student or admin.)

| Method & path | Who | Purpose |
|---|---|---|
| `POST /api/login` | public | Log in → `{ok, role, token}` or `401` |
| `GET /api/complaints` | any | List all complaints (`[]` when empty) |
| `GET /api/complaints/{id}` | any | Fetch one complaint, or `404` |
| `POST /api/complaints` | any | Submit a new complaint (starts **Pending**) |
| `PUT /api/complaints/{id}/status` | admin | Update status (`400` on invalid status) |
| `DELETE /api/complaints/resolved` | admin | Delete all Resolved → `{deleted: N}` |
| `GET /api/stats` | any | Dashboard counts `{total, pending, resolved}` |
