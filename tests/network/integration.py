"""Run against a disposable MySQL instance only. Requires mysql, mysqld and Qt on PATH."""
import concurrent.futures
import http.client
import json
import os
from pathlib import Path
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import zipfile
import time

ROOT = Path(__file__).resolve().parents[2]
BUILD = Path(sys.argv[1]).resolve()
FLAGS = getattr(subprocess, "CREATE_NO_WINDOW", 0)
# Exercise a non-default HTTP bind without exposing the test accounts to the LAN.
API_HOST = "127.0.0.2"


def port(host="127.0.0.1"):
    with socket.socket() as sock:
        sock.bind((host, 0))
        return sock.getsockname()[1]


def wait_for(proc, number, host="127.0.0.1"):
    for _ in range(200):
        if proc.poll() is not None:
            raise RuntimeError(f"Startup failure: {proc.args[0]}")
        try:
            with socket.create_connection((host, number), timeout=0.2):
                return
        except OSError:
            time.sleep(0.1)
    raise TimeoutError("Server did not start")


def run_tests(api_port):
    def call(route, token="", data=None, expected=200, key=""):
        method, path = route.split()
        headers = {"Content-Type": "application/json", "Connection": "close"}
        if token:
            headers["Authorization"] = "Bearer " + token
        if key:
            headers["Idempotency-Key"] = key
        conn = http.client.HTTPConnection(API_HOST, api_port, timeout=20)
        conn.request(method, "/api/v1" + path, None if data is None else json.dumps(data), headers)
        response = conn.getresponse()
        raw = response.read()
        conn.close()
        assert b"passwordHash" not in raw and b"passwordSalt" not in raw
        result = json.loads(raw)
        if isinstance(expected, tuple):
            assert response.status in expected, (route, response.status, result.get("message"))
            return response.status
        assert response.status == expected, (route, response.status, result.get("message"))
        return result["data"]

    def login(name, password):
        return call("POST /auth/login", data=dict(username=name, password=password))["token"]

    assert call("GET /health") == "ready"
    call("GET /readers", expected=401)
    reader = login("reader", "123456")
    admin = login("admin", "admin")
    call("GET /workers", reader, expected=403)
    call("GET /audit", reader, expected=403)
    call("POST /loans/borrow", reader, dict(bookId=1003, readerId=9, role=1), 403)
    call("POST /loans/borrow", admin, dict(bookId=1003), 403)
    assert call("GET /books?pageSize=1", reader)["total"] == 3
    assert call("GET /books?keyword=Primer", reader)["items"][0]["id"] == 1002
    call("GET /books?pageSize=101", reader, expected=400)
    actor = dict(id=0, employeeNo="L001", username="staff", name="Librarian", phone="",
                 role=1, enabled=True, lastLoginDate="", isSuperAdmin=True)
    call("POST /workers", admin, dict(worker=actor, password="staff-pass"))
    staff = login("staff", "staff-pass")
    assert not call("GET /auth/me", staff)["isSuperAdmin"]
    assert call("GET /readers", staff)["total"] == 1
    call("GET /statistics", staff)
    call("GET /dashboard", reader)
    call("GET /notifications", reader)
    subprocess.run([str(BUILD / "network_test"), "remoteUi"],
                   env=dict(os.environ, QT_QPA_PLATFORM="offscreen",
                            LIBRARY_DISPOSABLE_TEST_URL=f"http://{API_HOST}:{api_port}"),
                   check=True, timeout=90, creationflags=FLAGS)
    book = call("GET /books/1003", staff)
    book["total"] = 1
    call("PUT /books/1003", staff, book)
    call("PUT /books/1003", staff, book, 409)
    rev = call("GET /revisions", staff)["core"]
    loan = dict(bookId=1003)
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        list(pool.map(lambda _: call("POST /loans/borrow", reader, loan, key="same"), range(2)))
    assert call("GET /books/1003", staff)["available"] == 0
    assert call("GET /revisions", staff)["core"] == rev + 1
    call("POST /loans/renew", reader, loan, 409, key="same")
    call("POST /loans/return", reader, loan)
    assert call("GET /books/1003", staff)["available"] == 1
    other = dict(id=0, username="second", name="Second", phone="", type="Student",
                 enabled=True, blacklisted=False, lastLogin="")
    call("POST /readers", staff, dict(reader=other, password="second-password"))
    second = login("second", "second-password")
    with concurrent.futures.ThreadPoolExecutor(2) as pool:
        attempts = list(pool.map(lambda who: call("POST /loans/borrow", who, loan, (200, 409)),
                                 (reader, second)))
    assert sorted(attempts) == [200, 409], attempts
    winner, waiting = (reader, second) if attempts[0] == 200 else (second, reader)
    call("POST /reservations", waiting, loan)
    call("POST /loans/return", winner, loan)
    assert call("GET /reservations", waiting)["items"][0]["state"] == 1
    call("POST /loans/borrow", waiting, loan)
    call("POST /loans/renew", waiting, loan)
    call("POST /loans/return", waiting, loan)
    assert call("GET /books/1003", reader)["available"] == 1
    other_id = call("GET /auth/me", second)["userId"]
    call("POST /readers/blacklist", staff, dict(id=other_id, blacklisted=True))
    call("GET /auth/me", second, expected=401)
    call("POST /notices", admin, dict(title="Test", content="Notice"))
    assert call("GET /notices", admin)["total"] >= 1
    assert call("GET /audit", admin)["total"] > 0
    call("PUT /auth/password", reader, dict(currentPassword="wrong", password="new-pass"), 401)
    call("PUT /auth/password", reader, dict(currentPassword="123456", password="new-pass"))
    call("GET /books", reader, expected=401)
    reader = login("reader", "new-pass")
    call("POST /auth/logout", reader)
    call("GET /books", reader, expected=401)
    print("HTTP integration passed")


def main():
    with tempfile.TemporaryDirectory(dir=BUILD, prefix="mysql-test-") as temp:
        home = Path(temp)
        db_port = port()
        password = secrets.token_hex(20)
        init = home / "init.sql"
        init.write_text(f"ALTER USER 'root'@'localhost' IDENTIFIED BY '{password}';\n")
        args = ["mysqld", "--no-defaults", f"--datadir={home / 'db'}",
                "--bind-address=127.0.0.1", f"--port={db_port}", "--mysqlx=0", "--console"]
        subprocess.run(args + ["--initialize-insecure"], check=True, creationflags=FLAGS)
        db = subprocess.Popen(args + [f"--init-file={init}"], creationflags=FLAGS)
        env = dict(os.environ, MYSQL_PWD=password)
        client = ["--no-defaults", "-h127.0.0.1", f"-P{db_port}", "-uroot"]
        try:
            wait_for(db, db_port)
            subprocess.run(["mysql", *client, "--default-character-set=utf8mb4"],
                           input=(ROOT / "sql/library_mvp.sql").read_bytes(), env=env,
                           check=True, creationflags=FLAGS)
            init.unlink(missing_ok=True)
            api_port = port(API_HOST)
            db_env = dict(os.environ, LIBRARY_DB_HOST="127.0.0.1", LIBRARY_DB_PORT=str(db_port),
                          LIBRARY_DB_NAME="library_mvp", LIBRARY_DB_USER="root", LIBRARY_DB_PASSWORD=password)
            executable = BUILD / "LibraryServer"
            if len(sys.argv) > 2:
                packages = Path(sys.argv[2]).resolve()
                for name in ("LibraryServer", "LibraryClient"):
                    with zipfile.ZipFile(packages / (name + ".zip")) as archive:
                        assert archive.testzip() is None
                        archive.extractall(home)
                executable = home / "LibraryServer" / "LibraryServer.exe"
                db_env["PATH"] = os.path.join(os.environ["SystemRoot"], "System32")
                assert not (home / "LibraryClient" / "Qt6Sql.dll").exists()
                assert not (home / "LibraryClient" / "libmysql.dll").exists()
            server = subprocess.Popen([str(executable), "--host", API_HOST, "--port", str(api_port)],
                                      env=db_env, creationflags=FLAGS)
            try:
                wait_for(server, api_port, API_HOST)
                run_tests(api_port)
            finally:
                server.terminate()
                server.wait(timeout=10)
        finally:
            if db.poll() is None:
                if shutil.which("mysqladmin"):
                    subprocess.run(["mysqladmin", *client, "shutdown"], env=env, creationflags=FLAGS)
                try:
                    db.wait(timeout=10)
                except subprocess.TimeoutExpired:
                    db.terminate()
                    db.wait(timeout=15)
            # Windows may hold a transient file lock after the MySQL process exits.
            time.sleep(1)


if __name__ == "__main__":
    main()
