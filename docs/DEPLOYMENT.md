# Deployment

Check each provider's current free-tier rules before relying on them.

## 0. Put the code on GitHub
```bash
cd safeguard-iot
git init
git add .
git commit -m "SafeGuard IoT final project"
git branch -M main
git remote add origin https://github.com/YOUR-USER/safeguard-iot.git
git push -u origin main
```
`.gitignore` already excludes databases, `.env` and `firmware/include/secrets.h`. Never commit real passwords or keys.

## Option A (recommended): PythonAnywhere - free, persistent database, HTTPS
1. Create a free account at pythonanywhere.com (your site will be `https://YOUR-USER.pythonanywhere.com`).
2. Open a **Bash console** and run:
   ```bash
   git clone https://github.com/YOUR-USER/safeguard-iot.git
   mkvirtualenv sg --python=python3.10        # use a Python version offered on the Web tab
   pip install -r safeguard-iot/server/requirements.txt
   mkdir -p ~/safeguard-data
   ```
3. **Web** tab -> *Add a new web app* -> *Manual configuration* -> pick the same Python version.
   * Source code: `/home/YOUR-USER/safeguard-iot/server`
   * Virtualenv: `/home/YOUR-USER/.virtualenvs/sg`
4. Click the **WSGI configuration file** link and replace its content with:
   ```python
   import os, sys
   sys.path.insert(0, '/home/YOUR-USER/safeguard-iot/server')
   os.environ['SECRET_KEY'] = 'put-a-long-random-string-here'
   os.environ['ADMIN_PASSWORD'] = 'choose-a-strong-admin-password'
   os.environ['SEED_DEVICE_KEY'] = 'choose-a-device-key'
   os.environ['DATABASE_PATH'] = '/home/YOUR-USER/safeguard-data/safeguard.db'
   from wsgi import app as application
   ```
5. Press **Reload**. Open the URL, sign in as `admin`.
6. Free accounts must press the "extend" button on the Web tab now and then, or the site is disabled.

## Option B: Render (free web service)
1. Render dashboard -> *New* -> *Web Service* -> connect the GitHub repo.
2. Root directory `server`, build command `pip install -r requirements.txt`,
   start command `gunicorn wsgi:app --workers 2 --bind 0.0.0.0:$PORT`.
3. Environment variables: `SECRET_KEY`, `ADMIN_PASSWORD`, `SEED_DEVICE_KEY`.
4. Caveat: the free tier has an ephemeral disk, so the SQLite file is wiped on each deploy / restart, and the service
   sleeps when idle. Fine for a demo; for real use attach a paid disk or use PostgreSQL.

## Connect the device
1. In `firmware/include/secrets.h` set `CLOUD_URL` to `https://YOUR-SITE/api/device/ingest` and
   `CLOUD_DEVICE_KEY` to the device key (the `SEED_DEVICE_KEY` value, or the key shown when you register a device
   in *Admin -> Devices*).
2. Flash the firmware. Within about 10 seconds the dashboard shows the device ONLINE.
3. No hardware yet? `python tools/simulate_device.py --url https://YOUR-SITE --key YOUR-KEY --interval 5 --fault`

## Verify the deployment
* `https://YOUR-SITE/health` returns `{"status":"ok"}`.
* Login works, wrong password is rejected, a viewer account cannot open Settings / Admin.
* Readings appear and the History tab draws a chart.
