# libs/core

Felmodellen som alla bibliotek delar (bara headern `result.h`). Planen är `doc/plans/archive/2026-11-20_Grunder.md`, avsnitt 2.9.

- Inga undantag används för fel som kan förväntas. Funktionen returnerar `Result<T>`.
- `Error::message` är en svensk text till användaren, med sökväg. `detail` är teknisk text till loggen.
- Fönstren väljer åtgärd efter `code` och visar `message`.
