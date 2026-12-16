# Mapping to the assignment criteria

Weights: 20% planning, 10% system design, 50% development and implementation, 20% deployment.

| Requirement | Where it is met |
|---|---|
| **Project planning (20%)** | `docs/PLANNING.md`: problem, functional / non-functional requirements, scope, timeline (Gantt), risks, technology choices |
| **System design (10%)** | `docs/ARCHITECTURE.md` (diagrams, data flow, security design), `docs/DATABASE.md` (ERD), `docs/API.md` |
| **Frontend** | `server/static/index.html` (cloud dashboard); local device page in `firmware/src/web_page.h` |
| **Backend** | `server/app.py`, `auth.py`, `db.py` (Flask); device web server in `firmware/src/web_portal.cpp` |
| **Database** | SQLite with 5 related tables, indexes, retention; history aggregation in SQL |
| **APIs** | REST API (`docs/API.md`), device ingest endpoint, local device API |
| **Authentication** | Password login with hashing, JWT, login throttling, device API keys |
| **Authorization** | admin / viewer roles enforced on every route; tested (T08, T10) |
| **Fully functional features** | Measurement, local protection, remote limits and commands, history, events, user/device management |
| **Tested** | 24 automated tests (`docs/TEST_PLAN.md`) + hardware test checklist |
| **Documented** | README and `docs/` |
| **GitHub** | See `docs/DEPLOYMENT.md` step 0 |
| **Live server** | See `docs/DEPLOYMENT.md` (PythonAnywhere / Render) |
| **Demo and explanation** | `docs/DEMO_SCRIPT.md` with likely questions |
| **AI (only "wherever applicable")** | Not applicable to this project; extension idea in the README |

## Before submitting
- [ ] Repo pushed to GitHub (no secrets committed)
- [ ] Live URL works over HTTPS; admin and viewer accounts created
- [ ] Device (or simulator) reporting; hardware test table filled in
- [ ] Screenshots added to the report (login, dashboard, history, events, settings, GitHub)
- [ ] Dates in `docs/PLANNING.md` match what really happened
