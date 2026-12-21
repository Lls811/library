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

`MigrationManager::migrate()` creates the account, profile, worker, role, permission, and mapping tables on application startup. `src/application/AuthApplicationService.*` handles credential checks, account-state validation, login recording, and role permissions. Account maintenance is provided by `src/application/UserApplicationService.*`, while `src/infrastructure/repositories/MySqlUserRepository.*` and `MySqlAuthenticationRepository.*` handle persistence. The matching standalone MySQL DDL and seed data are in [`sql/team3_users.sql`](../sql/team3_users.sql).

Reader profile rows continue to use the existing `readers` table. Account rows use the same ID; staff accounts use IDs starting at 10000. Both types share the `users` table and unique login namespace. Role assignments are stored in `user_roles`; the permission catalog is seeded in `permissions` and `role_permissions`. Domain types are in `src/domain/User.h`, and password hashing is in `src/domain/AccountSecurity.*`.

Reader and staff profile/account changes are persisted one account at a time through repository interfaces and database transactions. Login timestamps are also updated per account. The application requires its configured MySQL connection; it does not fall back to process-local demo accounts when MySQL is unavailable.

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

- Write operations enforce authorization at application-service boundaries through the session actor and `IAuthorizationService`; Qt navigation/button visibility is only the interaction layer. The application is still a single-process desktop client without a server-side authorization gateway.
- Reader and staff records are disabled rather than physically deleted to preserve account and borrowing history.
- The database connection must be kept on a trusted network and should not be exposed directly to untrusted clients.
