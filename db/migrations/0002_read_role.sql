-- Migration 0002 - what the read-only user (fbm_read_test / fbm_read_live) may see. Stage 5a of STAGE5_CONNECTIVITY_PLAN.md.
-- The user itself is created first by tools/stage5a_dell.sh (users belong to the whole server, not to one database).
-- The runner supplies the psql variable :read_role. SELECT only, on exactly these four tables; nothing else, ever.
-- schema_migrations is deliberately NOT readable by this user.
GRANT USAGE ON SCHEMA fbm TO :"read_role";
GRANT SELECT ON fbm.environment, fbm.sheet, fbm.entry, fbm.ingest_log TO :"read_role";
