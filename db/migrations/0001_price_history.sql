-- Migration 0001 - the price-history tables (POSTGRES_INTEGRATION_PROPOSAL.md sections 6.4, 6.5, 3.2).
-- Run only by tools/fbm_migrate.sh, logged in AS the owner user of the database (fbm_owner_test / fbm_owner_live).
-- The runner supplies two psql variables:  :env (test or live)   :app_role (fbm_app_test or fbm_app_live)
-- The database is DERIVED data: it can always be rebuilt from the .fbd files. Nothing here is the master copy.

REVOKE ALL ON SCHEMA public FROM PUBLIC;            -- this database's public schema only
CREATE SCHEMA fbm;                                   -- owned by the connected (owner) user
GRANT USAGE ON SCHEMA fbm TO :"app_role";
-- No ALTER DEFAULT PRIVILEGES anywhere: every table below is granted explicitly, so nothing is granted by accident.

CREATE TABLE fbm.environment (
    singleton     boolean     PRIMARY KEY DEFAULT true CHECK (singleton),              -- only one row can ever exist
    env           text        NOT NULL CHECK (env IN ('test','live','scratch')),
    restored_from text        CHECK (restored_from IN ('test','live')),
    set_at        timestamptz NOT NULL DEFAULT now()
);
INSERT INTO fbm.environment (env) VALUES (:'env');
GRANT SELECT ON fbm.environment TO :"app_role";

CREATE TABLE fbm.schema_migrations (
    version     int         PRIMARY KEY,
    description text        NOT NULL,
    applied_at  timestamptz NOT NULL DEFAULT now(),
    checksum    text        NOT NULL
);
GRANT SELECT ON fbm.schema_migrations TO :"app_role";

-- One row per finalised trading day.
CREATE TABLE fbm.sheet (
    finalized_date      date        PRIMARY KEY,
    source_name         text        NOT NULL,
    source_fingerprint  text        NOT NULL CHECK (length(source_fingerprint) = 64),
    fingerprint_version smallint    NOT NULL,
    entry_count         int         NOT NULL CHECK (entry_count >= 0),
    app_version         text,
    ingested_at         timestamptz NOT NULL DEFAULT now()
);
GRANT SELECT, INSERT, DELETE ON fbm.sheet TO :"app_role";

-- One row per entry (line) of a day, in file order. Raw text is stored exactly as in the file; nothing is guessed or filled in.
CREATE TABLE fbm.entry (
    finalized_date    date          NOT NULL REFERENCES fbm.sheet (finalized_date) ON DELETE CASCADE,
    line_no           int           NOT NULL,
    supplier          text          NOT NULL,
    species           text          NOT NULL,
    kgs               numeric(9,1)  NOT NULL CHECK (kgs >= 0),
    price             numeric(12,4) NOT NULL CHECK (price >= 0),
    entry_date        date,                                                  -- NULL = the file had no date; never filled in
    price_flagged     boolean       NOT NULL,
    line_type_stored  text          CHECK (line_type_stored IN ('sale','distributed','fee')),   -- NULL = the file had no type
    PRIMARY KEY (finalized_date, line_no)
);
GRANT SELECT, INSERT, DELETE ON fbm.entry TO :"app_role";

-- Append-only record of what the ingest process did. No foreign key: it must outlive a deleted day.
CREATE TABLE fbm.ingest_log (
    id               bigint      GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    at               timestamptz NOT NULL DEFAULT now(),
    action           text        NOT NULL CHECK (action IN ('insert','replace','delete')),
    finalized_date   date        NOT NULL,
    old_fingerprint  text,
    new_fingerprint  text,
    old_entry_count  int,
    new_entry_count  int,
    source_label     text,
    ingest_host      text,
    note             text
);
GRANT SELECT, INSERT ON fbm.ingest_log TO :"app_role";          -- never UPDATE or DELETE
