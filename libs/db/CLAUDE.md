# libs/db

SQLite-lagret. SQLite tas statiskt ur MSYS2 (`libsqlite3.a`) via `find_library` före `find_package`, så att exe-filen inte behöver någon DLL.

- **Aldrig mot en fil på en nätverksresurs.** Projektfilen arbetas på i en lokal kopia (se `libs/projectdb`).
- En anslutning får flyttas mellan trådar men aldrig användas av två samtidigt.
- Alla fel är `core::Result` med kod enligt tabellen i `database.h`. Inga SQLite-typer syns i headern utöver framåtdeklarationerna.
- `migrate` kör de steg som saknas, tillsammans med `application_id` och `user_version`, i en enda `BEGIN IMMEDIATE`-transaktion. Stegen måste leva så länge programmet.
- `Database` har en publik förvald konstruktor som ger ett tomt flyttat-från-läge. `ProjectDb` kräver den.
