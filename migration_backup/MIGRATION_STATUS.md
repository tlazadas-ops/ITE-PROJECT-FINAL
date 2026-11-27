# SQLite to text file migration plan and export

## Planned application changes

1. Back up the existing LocalAppData SQLite database before changing application code.
2. Inventory all tables and database methods; keep the existing `StudentDatabase` API so UI modules continue using the same operations.
3. Store each domain in a separate UTF-8 text file using a documented escaped record format and atomic temp-file replacement.
4. Preserve account credentials in the existing DPAPI-protected account store; do not export credentials into plaintext.
5. Port CRUD and analytics behavior, then remove SQLite headers, source, and project entries only after the app builds without them.
6. Compare imported record counts and relationships against the preserved database, then exercise app flows.

## Current data backup and export

The live database was found at `%LocalAppData%\DFCAMCLP\StudentRecordSystem\Database\student_records.db`.
A byte-for-byte backup is at `migration_backup/student_records.db` (SHA-256: `4312656C95831A782A48F3A40BAAAB7CCB5015DC9BCB7A9E392295D50CCAD5CE`).
The export in `data/` was read from the backup. It uses CSV-style quoting: one header row, comma-separated fields, double-quoted values, and embedded quotes doubled. Each table is in its own `.txt` file.

| Table | Exported records |
| --- | ---: |
| students | 5 |
| grades | 13 |
| attendance | 1 |
| digital_student_ids | 3 |
| student_achievements | 0 |
| activity_logs | 98 |

## Status

This is a data export and safety checkpoint, not a completed application migration. `Phase3Database.cpp` still uses SQLite and the Visual Studio project still compiles `sqlite3.c`; no app code was changed in this checkpoint. The export utility was compiled from the repository's SQLite amalgamation and run against the backup. The original database remains intact. Before this export is used as the app's live store, the storage module and all database methods still need to be ported and verified.
