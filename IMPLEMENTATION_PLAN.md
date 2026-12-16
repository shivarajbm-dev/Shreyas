# Hostel Connect — Web App Implementation Plan

> **For builders:** This plan turns the "Hostel Connect" C console program from the
> project PPT into a deployable web application with a **C backend**, a real
> **SQLite database**, and a **free live deployment on Render** — while keeping the
> backend 100% in C. Work task by task, top to bottom. Each task ends with a
> check you can run and a commit. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Deploy Hostel Connect as a live web app (browser front-end + C backend
API + SQLite) that students and admins use over the internet, free, with the
source on GitHub to show reviewers.

**Architecture:** One C program *is* the web server (using the single-file
**Mongoose** HTTP library). It serves the static HTML/CSS/JS pages **and** a JSON
REST API. Data lives in a **SQLite** database accessed from C. The whole thing is
packaged in a **Docker** container and deployed on **Render**'s free tier. Code is
versioned on **GitHub**.

**Tech Stack:**
- Front end: **HTML5, CSS3, vanilla JavaScript** (`fetch` for API calls)
- Backend: **C (C11)** + **Mongoose** embedded HTTP server
- Database: **SQLite** (`libsqlite3`, accessed from C)
- Build: **GCC + Make**
- Container: **Docker**
- Hosting (live demo): **Render** (free web service)
- Source hosting: **Git + GitHub**

**Spec:** `Hostel_Connect_with_complete_C_code (1).pptx` (the project PPT). This
plan preserves every feature and rule from that deck; the deck's console C program
(slides 13–23) is the behavioral reference for the backend logic.

---

## Global Constraints

Copied from the PPT and the agreed stack. Every task must honor these.

- **Backend language is C (C11), compiled with `gcc`.** No backend logic in JS.
  (JS is only front-end + `fetch` calls.)
- **The five complaint fields are exactly:** `id`, `room`, `category`,
  `description`, `status`. (PPT slide 7.)
- **Status values are exactly these three strings:** `Pending`, `In progress`,
  `Resolved`. (PPT slides 4, 7, 17.)
- **Complaint categories offered:** `Water`, `Electrical`, `Wi-Fi`, `Cleaning`,
  `Other`. (PPT slide 14.)
- **Complaint IDs start at 1001** and increase. (PPT slide 7, `nextId = 1001`.)
- **Demo credentials (hard-coded, demo only):** student `student` / `student123`,
  admin `admin` / `admin123`. (PPT slide 19 + 23.) The README must state these are
  for demonstration only and not secure for production (PPT slide 23 note).
- **All SQL uses parameterized queries** (`sqlite3_bind_*`), never string
  concatenation — correctness and basic injection safety.
- **The server reads its port from the `PORT` environment variable** (Render sets
  this), defaulting to `8000` locally.
- **Two roles only:** Student and Admin, each with its own portal (PPT slide 3).

## Review Focus

Inputs/conditions the PPT implies but that are easy to get wrong. Each has a test
pinned to its owning task.

1. **Empty database (no complaints yet):** `GET /api/complaints` must return `[]`
   and the pages must show "No complaints yet", not error or blank-crash. *(Task 2/3/6)*
2. **Unknown complaint ID** on track/search: API returns `404` with a JSON message;
   UI shows "Complaint #X not found", matching the console program's behavior. *(Task 3)*
3. **Invalid status value** on update (anything not one of the three): API rejects
   with `400`, DB is unchanged. *(Task 3)*
4. **Admin-only actions without login** (update status, delete resolved): API
   returns `401`; a student token cannot perform them. *(Task 4)*
5. **Special characters in description** (quotes, apostrophes, e.g. "Room's fan
   won't work"): stored and returned intact via parameterized queries. *(Task 2)*

---

## File Structure

```
Project/
├── backend/
│   ├── mongoose.c          # vendored library (single file)
│   ├── mongoose.h          # vendored library header
│   ├── main.c              # server startup + HTTP routing + handlers
│   ├── db.c                # SQLite data layer (implementation)
│   ├── db.h                # SQLite data layer (interface)
│   ├── auth.c              # login check + admin token check
│   ├── auth.h              # auth interface
│   └── Makefile            # builds ./server
├── frontend/
│   ├── index.html          # landing + Student/Admin login
│   ├── student.html        # student portal (submit, view, track)
│   ├── admin.html          # admin dashboard (view, search, update, delete, stats)
│   ├── css/styles.css      # dark-navy + gold theme from the PPT
│   └── js/
│       ├── api.js          # fetch helpers + token storage
│       ├── student.js      # student page logic
│       └── admin.js        # admin page logic
├── Dockerfile              # build C + run server
├── .gitignore              # ignore build artifacts, *.db
├── README.md               # overview, run steps, demo credentials
└── IMPLEMENTATION_PLAN.md  # this file
```

**Responsibilities:** `db.*` is the only code that talks to SQLite. `auth.*` is the
only code that validates credentials/tokens. `main.c` wires HTTP requests to those
two modules and serves static files — it holds no SQL and no password strings
directly. Front-end files never contain business rules; they call the API.

---

## API Design (the contract between front-end and C backend)

All responses are JSON. Admin-only routes require header `Authorization: Bearer <token>`.

| Method & path | Who | Purpose | Body → Response |
|---|---|---|---|
| `POST /api/login` | both | Log in | `{role, username, password}` → `{ok, role, token}` or `401` |
| `GET /api/complaints` | both | List all complaints | → `[ {id,room,category,description,status}, ... ]` |
| `GET /api/complaints/{id}` | both | Track/search one | → complaint object or `404` |
| `POST /api/complaints` | student | Submit new complaint | `{room,category,description}` → `{id,status:"Pending"}` |
| `PUT /api/complaints/{id}/status` | admin | Update status | `{status}` → `{ok}` / `400` / `404` |
| `DELETE /api/complaints/resolved` | admin | Delete all Resolved | → `{deleted: N}` |
| `GET /api/stats` | both | Dashboard counts | → `{total, pending, resolved}` |

This maps the PPT functions: `addComplaint`→POST, `viewComplaints`→GET list,
`searchComplaint`→GET by id, `updateStatus`→PUT status, `deleteResolved`→DELETE
resolved, plus `stats` for the Results dashboard (PPT slide 9).

---

## Task 0: Project setup & GitHub repo

**Files:** Create folder tree above (empty files ok), `.gitignore`, `README.md`.

- [ ] **Step 1:** Create the folders `backend/`, `frontend/css/`, `frontend/js/`.
- [ ] **Step 2:** Write `.gitignore` containing: `server`, `*.o`, `*.db`, `/data/`.
- [ ] **Step 3:** Write a starter `README.md` (project title, one-line description,
      "Tech Stack" table from this plan, placeholder for live URL).
- [ ] **Step 4:** `git init`, commit, create a GitHub repo, and push.

Verify: the repo is visible on GitHub with the folder structure.

```bash
git init && git add . && git commit -m "chore: project scaffold"
# create repo on github.com, then:
git remote add origin <your-repo-url> && git push -u origin main
```

---

## Task 1: Minimal C web server (Mongoose "hello")

**Files:**
- Add: `backend/mongoose.c`, `backend/mongoose.h` (download from the Mongoose repo,
  `cesanta/mongoose`, the two files only).
- Create: `backend/main.c`, `backend/Makefile`.

**Interfaces:**
- Produces: a runnable `./server` binary that listens on `PORT` (env, default 8000).

- [ ] **Step 1:** Vendor Mongoose — place `mongoose.c` and `mongoose.h` in `backend/`.
- [ ] **Step 2:** Write `main.c`: create `mg_mgr`, read port from `getenv("PORT")`
      (fallback `"8000"`), `mg_http_listen` on `http://0.0.0.0:<port>`, event handler
      replies `"Hostel Connect API running"` to any request, loop with `mg_mgr_poll`.
- [ ] **Step 3:** Write `Makefile`: `server: main.c mongoose.c` compiled with
      `gcc -W -Wall -o server main.c mongoose.c -lpthread`.
- [ ] **Step 4:** Build and run.

      Run: `cd backend && make && ./server`
      Expected: prints a listening message; no errors.
- [ ] **Step 5:** Verify over HTTP.

      Run: `curl http://localhost:8000/`
      Expected: `Hostel Connect API running`
- [ ] **Step 6:** Commit (`feat: minimal C HTTP server with mongoose`).

---

## Task 2: SQLite data layer (`db.c` / `db.h`)

**Files:**
- Create: `backend/db.h`, `backend/db.c`.
- Modify: `backend/Makefile` (add `db.c`, link `-lsqlite3`).

**Interfaces (Produces — later tasks call these):**
```c
// db.h
int  db_init(const char *path);                 // open DB, create table if absent; 0 = ok
void db_seed_if_empty(void);                     // insert 3 sample complaints ONLY when table is empty
int  db_add(int room, const char *category,
            const char *description);           // returns new complaint id (first id 1001)
char *db_list_json(void);                        // caller frees; "[]" when empty
char *db_get_json(int id);                        // caller frees; NULL if not found
int  db_update_status(int id, const char *status);// 0 ok, -1 not found, -2 invalid status
int  db_delete_resolved(void);                    // returns count deleted
void db_stats(int *total, int *pending, int *resolved);
```

Schema (created by `db_init`):
```sql
CREATE TABLE IF NOT EXISTS complaints (
  id          INTEGER PRIMARY KEY,         -- starts at 1001 (see seed)
  room        INTEGER NOT NULL,
  category    TEXT    NOT NULL,
  description TEXT    NOT NULL,
  status      TEXT    NOT NULL DEFAULT 'Pending',
  created_at  TEXT    DEFAULT (datetime('now'))
);
```
`db_init` only creates the table (never seeds). `db_seed_if_empty` inserts the
sample rows (ids 1001, 1002, 1003) **only when the table is empty**, so the demo
always has data; the server calls it at startup, the test does not. `db_add`
computes the next id as `SELECT COALESCE(MAX(id),1000)+1` — so the first real
complaint is id **1001** even when seeding was skipped. `db_update_status`
rejects any status not in {`Pending`,`In progress`,`Resolved`}. All queries use
`sqlite3_prepare_v2` + `sqlite3_bind_*`.

- [ ] **Step 1: Write the failing test.** Create `backend/test_db.c` with a `main`
      that: calls `db_init("test.db")` on a fresh file; asserts `db_list_json()`
      returns `"[]"`; adds one complaint with a description containing an
      apostrophe (`"Room's fan won't work"`); asserts `db_get_json(1001)` contains
      that exact text; asserts `db_update_status(1001,"Bananas") == -2`; asserts
      `db_update_status(1001,"Resolved") == 0`; asserts `db_delete_resolved() == 1`.
- [ ] **Step 2:** Add a `make test` rule compiling `test_db.c db.c -lsqlite3`. Run it.

      Expected: FAIL (db functions not implemented / link error).
- [ ] **Step 3:** Implement `db.c` against `db.h` using the SQLite C API
      (`sqlite3_open`, `_prepare_v2`, `_bind_int`/`_bind_text`, `_step`,
      `_column_*`, `_finalize`). Build JSON strings with `snprintf` into a grown
      buffer; escape `"` and `\` in text values.
- [ ] **Step 4:** Run `rm -f test.db && make test && ./test_db`.

      Expected: PASS (all asserts hold) — covers Review Focus #1 and #5.
- [ ] **Step 5:** Commit (`feat: sqlite data layer for complaints`).

---

## Task 3: REST API for complaints (wire `db` into `main.c`)

**Files:** Modify `backend/main.c`.

**Interfaces:**
- Consumes: all `db_*` functions from Task 2.
- Produces: the public routes `GET/POST /api/complaints`,
  `GET /api/complaints/{id}`, `PUT /api/complaints/{id}/status`,
  `DELETE /api/complaints/resolved`, `GET /api/stats`.

- [ ] **Step 1:** Call `db_init(getenv("DB_PATH") ?: "hostel.db")` then
      `db_seed_if_empty()` once at startup, before the server loop.
- [ ] **Step 2:** In the event handler, match routes with `mg_http_match_uri`.
      For bodies, parse JSON with `mg_json_get_long` / `mg_json_get_str`. Reply with
      `mg_http_reply(c, code, "Content-Type: application/json\r\n", "%s", body)`.
      - `GET /api/complaints` → `db_list_json()`
      - `GET /api/complaints/{id}` → `db_get_json(id)`; if NULL → `404 {"error":"not found"}`
      - `POST /api/complaints` → `db_add(...)` → `201 {"id":...,"status":"Pending"}`
      - `PUT /api/complaints/{id}/status` → `db_update_status`; `-1`→404, `-2`→400
      - `DELETE /api/complaints/resolved` → `{"deleted":N}`
      - `GET /api/stats` → `db_stats(...)` → `{total,pending,resolved}`
- [ ] **Step 3:** Run the server and verify each route with `curl`:

      ```bash
      curl -X POST localhost:8000/api/complaints \
        -H 'Content-Type: application/json' \
        -d '{"room":204,"category":"Electrical","description":"Room fan not working"}'
      curl localhost:8000/api/complaints
      curl localhost:8000/api/complaints/1001
      curl localhost:8000/api/complaints/9999        # expect 404
      curl -X PUT localhost:8000/api/complaints/1001/status \
        -H 'Content-Type: application/json' -d '{"status":"Oops"}'   # expect 400
      curl localhost:8000/api/stats
      ```
      Expected: outputs match the table above (covers Review Focus #2 and #3).
- [ ] **Step 4:** Commit (`feat: complaints REST API`).

---

## Task 4: Authentication (login + admin-only protection)

**Files:** Create `backend/auth.h`, `backend/auth.c`; modify `backend/main.c`,
`backend/Makefile`.

**Interfaces:**
```c
// auth.h
const char *auth_login(const char *role,
                       const char *user, const char *pass); // returns token or NULL
int         auth_is_admin(const char *bearer_token);        // 1 if valid admin token
```
Implementation: compare against the demo credentials (Global Constraints). On
success return a token string — for admin, a per-process random token generated at
startup; for student, a separate token. `auth_is_admin` checks the bearer token
equals the admin token.

- [ ] **Step 1:** Implement `auth.c`: hard-coded demo creds, generate an admin token
      and a student token at startup, `auth_login` validates and returns the right
      token, `auth_is_admin` compares.
- [ ] **Step 2:** Add route `POST /api/login` in `main.c` → `{ok,role,token}` or 401.
- [ ] **Step 3:** Guard admin routes: for `PUT /api/complaints/{id}/status` and
      `DELETE /api/complaints/resolved`, read the `Authorization` header; if
      `auth_is_admin` is false → `401 {"error":"admin login required"}`.
- [ ] **Step 4:** Verify with `curl`:

      ```bash
      curl -X POST localhost:8000/api/login -d '{"role":"admin","username":"admin","password":"admin123"}'
      # copy the token, then:
      curl -X DELETE localhost:8000/api/complaints/resolved          # expect 401
      curl -X DELETE localhost:8000/api/complaints/resolved -H 'Authorization: Bearer <token>'  # expect 200
      curl -X POST localhost:8000/api/login -d '{"role":"admin","username":"admin","password":"wrong"}'  # expect 401
      ```
      Expected: matches comments (covers Review Focus #4).
- [ ] **Step 5:** Commit (`feat: demo auth with admin-protected routes`).

---

## Task 5: Front-end pages (served by the C server)

**Files:** Create `frontend/index.html`, `student.html`, `admin.html`,
`css/styles.css`, `js/api.js`, `js/student.js`, `js/admin.js`. Modify `main.c` to
serve the `frontend/` directory for non-`/api` paths via `mg_http_serve_dir`.

**Interfaces:**
- Consumes: the API from Tasks 3–4.
- `api.js` produces helpers: `login(role,u,p)`, `getComplaints()`,
  `getComplaint(id)`, `submitComplaint(room,cat,desc)`, `updateStatus(id,status)`,
  `deleteResolved()`, `getStats()` — storing the token in `sessionStorage`.

Pages (match the PPT visuals — dark navy `#16213A`, gold `#E8A94B`, cream cards):
- **index.html** — "Hostel Connect" title + two login cards (Student / Admin), per
  PPT slides 1 & 3.
- **student.html** — submit form (Room number, Category dropdown with the 5
  categories, Description) + "My complaints" list + "Track by ID" box. PPT slides 3, 9.
- **admin.html** — stats row (Total / Pending / Resolved, PPT slide 9), complaints
  table, search-by-id, per-row status dropdown (Pending/In progress/Resolved), and
  a "Delete resolved" button. PPT slides 3, 6.

- [ ] **Step 1:** In `main.c`, serve static files: if the URI does not start with
      `/api`, call `mg_http_serve_dir(c, hm, &opts)` with `opts.root_dir="frontend"`.
- [ ] **Step 2:** Build `index.html` + `styles.css` (theme) + `api.js`. Login posts
      to `/api/login`, stores token+role, redirects to the right portal.
- [ ] **Step 3:** Build `student.html` + `student.js`: submit complaint, list all,
      track by id; show "No complaints yet" when the list is empty (Review Focus #1).
- [ ] **Step 4:** Build `admin.html` + `admin.js`: load stats + table, change status
      (sends token), delete resolved (sends token), search by id.
- [ ] **Step 5:** Verify in a browser at `http://localhost:8000`: log in as student,
      submit a complaint; log in as admin, see it, move it Pending→In progress→
      Resolved, watch stats update, delete resolved.
- [ ] **Step 6:** Commit (`feat: student and admin web UI`).

---

## Task 6: Containerize with Docker

**Files:** Create `Dockerfile` in the project root.

- [ ] **Step 1:** Write `Dockerfile`: start from a C build image
      (e.g. `gcc:13`), `apt-get install -y libsqlite3-dev`, copy the repo,
      `RUN cd backend && make`, expose the port, and `CMD` run the server with
      `DB_PATH=/data/hostel.db` and the working dir set so `frontend/` is reachable.
- [ ] **Step 2:** Build and run locally:

      ```bash
      docker build -t hostel-connect .
      docker run -p 8000:8000 -e PORT=8000 -v "$PWD/data:/data" hostel-connect
      ```
      Expected: app reachable at `http://localhost:8000`; data persists across
      container restarts because `/data` is a mounted volume.
- [ ] **Step 3:** Confirm the empty-DB path works in the container (fresh volume →
      pages show seeded sample data, no crash).
- [ ] **Step 4:** Commit (`build: dockerize the C server`).

---

## Task 7: Deploy to Render (free) + persistence note

**Files:** none required (optional `render.yaml`); README update.

- [ ] **Step 1:** Push all work to GitHub (`git push`).
- [ ] **Step 2:** On Render: **New → Web Service → Build from a Dockerfile**, connect
      the GitHub repo. Render provides `PORT`; the server already reads it.
- [ ] **Step 3:** Deploy. Wait for the build, then open the `https://<name>.onrender.com`
      URL and run the full student→admin demo flow from Task 5 over the internet.
- [ ] **Step 4: Persistence decision (free tier).** Render's free web service uses
      **ephemeral** storage — the SQLite file resets when the service sleeps/redeploys.
      For the demo this is acceptable because `db_seed_if_empty` **re-seeds sample complaints
      on startup**, so the app is never empty for reviewers. Document this in the
      README. *(For permanent storage later: attach a Render persistent disk at
      `/data`, or switch the data layer to a managed Postgres — out of scope here.)*
- [ ] **Step 5:** Put the live URL in `README.md`; commit and push.

Verify: the live URL works in an incognito window on another device.

---

## Task 8: Demo polish & handover

**Files:** Modify `README.md`; adjust `db_init` seed data.

- [ ] **Step 1:** Set the `db_seed_if_empty` sample data to mirror the PPT so the
      demo looks like the slides: `#1001 Wi-Fi not working — Resolved`,
      `#1002 Water supply issue — Pending`, `#1003 Room fan not working — In progress`
      (PPT slides 1 & 9).
- [ ] **Step 2:** Finalize `README.md`: project summary, live URL, **demo logins**
      (`student`/`student123`, `admin`/`admin123`) with the "demo only, not secure
      for production" note from PPT slide 23, local run steps, and the tech-stack table.
- [ ] **Step 3:** Final end-to-end check on the live URL; confirm stats match the
      three seeded complaints (Total 3 / Pending 1 / Resolved 1 after seeding).
- [ ] **Step 4:** Commit and push (`docs: demo seed data and reviewer README`).

---

## How this covers the whole PPT

| PPT slide(s) | Covered by |
|---|---|
| 1 Title / sample complaints | Task 5 (index), Task 8 (seed data) |
| 2 Introduction | README summary (Task 0/8) |
| 3 Features (student/admin portals) | Tasks 3, 4, 5 |
| 4 Workflow (Pending→In progress→Resolved) | Global Constraints, Tasks 2, 3, 5 |
| 5 Technologies used | Whole stack (CGI→Mongoose, file→SQLite, Apache→Render) |
| 6 Algorithm (9 steps) | Tasks 3–5 (the API + UI flow) |
| 7 Program structure (fields + functions) | Task 2 schema + `db_*`, Task 3 routes |
| 8 C concepts (structs, files, functions…) | Task 2 (SQLite replaces raw files), Task 3 |
| 9 Results dashboard | `GET /api/stats` (Task 3) + admin UI (Task 5) |
| 10 Team & work distribution | README (assign tasks to members) |
| 11 Conclusion / future scope | README |
| 13–23 Complete C code + run steps | Behavioral reference for `db.c`/`main.c`; run steps become Docker/Render |
```
