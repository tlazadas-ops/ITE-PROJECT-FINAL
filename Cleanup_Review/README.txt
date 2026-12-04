Cleanup Review Notes

Moved from: data\data\
Moved to:   Cleanup_Review\data\data\
Date:       2026-11-28

Reason: all nine TXT files were byte-for-byte SHA-256 matches of corresponding files in the active project data\ folder. Source inspection confirms the application seeds from the executable's data\ folder and does not reference data\data\. The files are preserved here for review; nothing was deleted.
