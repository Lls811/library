# Team 3: User and Staff Management

## Features

- Search, add, and edit reader profiles and accounts.
- Search, add, and edit staff accounts; assign librarian, administrator, or statistician roles.
- Enable or disable accounts, manage the reader blacklist, and reset account passwords.
- Let signed-in users change their own password.
- Record each account's last successful login.
- Restrict book/reader/staff management tabs by role. Readers can browse the catalog and borrow only for themselves.

Passwords are stored as salted PBKDF2-HMAC-SHA256 hashes, never as plaintext. New or changed passwords must contain at least five characters.

## Database

`LibraryDatabase::createSchema()` creates the account, profile, worker, role, permission, and mapping tables on application startup. The matching standalone MySQL DDL and seed data are in [`sql/team3_users.sql`](../sql/team3_users.sql).

Reader profile rows continue to use the existing `readers` table. Account rows use the same ID; staff accounts use IDs starting at 10000. Both types share the `users` table and unique login namespace. Role assignments are stored in `user_roles`; the permission catalog is seeded in `permissions` and `role_permissions`.

If MySQL/ODBC is unavailable, the demo accounts remain usable for the current process, but changes are not persisted; the application reports this in the status bar.

## Demo Accounts

- Administrator: `admin` / `admin`
- Reader: `reader` / `123456`

Change these demo passwords before using a database with real user data.

## Tests

Run the focused service tests from the build directory:

```powershell
cmake --build build --target team3_users_test
ctest --test-dir build --output-on-failure
```

The tests cover a PBKDF2 reference vector, password verification, duplicate usernames, reader search/status/password/login updates, staff role/password/last-login updates, and the role permission matrix.

## Known Limitations

- Role permissions are currently enforced in the Qt interface; the service API is intended for use by this single-process application.
- Reader and staff records are disabled rather than physically deleted to preserve account and borrowing history.
- MySQL persistence requires a compatible MySQL ODBC driver and was not verified as part of this module implementation.
