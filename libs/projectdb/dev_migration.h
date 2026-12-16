#pragma once
#include <string_view>

// Utvecklingsmigreringen för projektdatabasen: stegen efter v0.1.0 (steg 1 i project_db.cpp).
// Varje commit som ändrar schemat får ett nytt steg sist; ett committat steg ändras aldrig.
// Vid 1.0.0 slås alla steg ihop till ett nytt steg 1, och den här filen töms.

namespace kalkyl::projectdb::dev {

// Steg 2 (user_version 1 -> 2): linkopiorna, Dokumentationens värden, normalspannsberäkningarna
// och kopplingarna. IF NOT EXISTS gör att steget tål en fil som redan har tabellerna.
// Tabellerna är inte STRICT, så att äldre SQLite-verktyg också kan läsa filen.
inline constexpr std::string_view kStep2 = R"sql(
-- Linorna som projektet använder: kopior av linregistrets linor (Lindata B-N), unika på namn.
-- Inga CHECK på värdena: reglerna ligger i conductor::validateConductor.
CREATE TABLE IF NOT EXISTS project_conductor (
    id                    INTEGER PRIMARY KEY AUTOINCREMENT,
    name                  TEXT NOT NULL COLLATE NOCASE UNIQUE,
    type                  TEXT NOT NULL DEFAULT '',
    area_mm2              REAL NOT NULL,
    diameter_mm           REAL NOT NULL,
    e_initial_mpa         REAL NOT NULL,
    e_permanent_mpa       REAL NOT NULL,
    e_initial_limit_mpa   REAL NOT NULL,
    eiv_constant          REAL NOT NULL,
    alpha_e6_per_c        REAL NOT NULL,
    creep_strain_permille REAL NOT NULL,
    creep_temp_c          REAL NOT NULL,
    weight_n_per_m        REAL NOT NULL,
    breaking_load_kn      REAL,
    copied_utc            TEXT NOT NULL
);
-- Fliken Dokumentation: en rad per uppgift med värde eller referens.
-- value är kanonisk text: tal med punkt, val som text, linans namn för linraderna.
CREATE TABLE IF NOT EXISTS doc_value (
    key       TEXT PRIMARY KEY NOT NULL,
    value     TEXT NOT NULL DEFAULT '',
    reference TEXT NOT NULL DEFAULT ''
);
-- Normalspannsberäkningarna. De beror bara på stolparna, inte på någon lina.
-- Gränserna är kontrollerna 1-5 (Excel R16, R19, R22, R26, R30).
CREATE TABLE IF NOT EXISTS normal_span (
    id              INTEGER PRIMARY KEY AUTOINCREMENT,
    note           TEXT NOT NULL DEFAULT '',
    limit_longest   REAL NOT NULL DEFAULT 1.5,
    limit_shortest  REAL NOT NULL DEFAULT 0.5,
    limit_adjacent  REAL NOT NULL DEFAULT 2.5,
    limit_local_min REAL NOT NULL DEFAULT 0.95,
    limit_local_max REAL NOT NULL DEFAULT 1.15,
    created_utc     TEXT NOT NULL,
    modified_utc    TEXT NOT NULL
);
-- Stolparna i tabellens ordning. length_m är spannet före stolpen; NULL = tom cell.
CREATE TABLE IF NOT EXISTS normal_span_pole (
    span_id  INTEGER NOT NULL REFERENCES normal_span(id) ON DELETE CASCADE,
    position INTEGER NOT NULL,
    pole     TEXT NOT NULL DEFAULT '',
    length_m REAL,
    height_m REAL,
    PRIMARY KEY (span_id, position)
);
-- Vilken beräkning en rad i Dokumentation visar: högst en per rad, en beräkning på flera rader.
CREATE TABLE IF NOT EXISTS doc_normal_span (
    doc_key TEXT PRIMARY KEY NOT NULL,
    span_id INTEGER NOT NULL REFERENCES normal_span(id) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS doc_normal_span_span ON doc_normal_span(span_id);
)sql";

// Steg 3 (user_version 2 -> 3): linberäkningarna med sina 15 lastfall och kopplingen till
// raderna "Linberäkning ..." i Dokumentation. IF NOT EXISTS som i steg 2.
inline constexpr std::string_view kStep3 = R"sql(
-- Linberäkningarna enligt arket Linberäkning. doc_source NULL = manuell, med lindatat som egen
-- kopia (cond_name NULL = inget lindata, '' = lindata utan namn). Annars nyckeln för raden som
-- linan, an, sigma0, min och max hämtas ur; då är cond_*, normal_span_m och tension_mpa NULL.
CREATE TABLE IF NOT EXISTS line_calc (
    id                         INTEGER PRIMARY KEY AUTOINCREMENT,
    note                       TEXT NOT NULL DEFAULT '',
    mode                       TEXT NOT NULL DEFAULT 'new',
    doc_source                 TEXT,
    cond_name                  TEXT,
    cond_type                  TEXT NOT NULL DEFAULT '',
    cond_area_mm2              REAL,
    cond_diameter_mm           REAL,
    cond_e_initial_mpa         REAL,
    cond_e_permanent_mpa       REAL,
    cond_e_initial_limit_mpa   REAL,
    cond_eiv_constant          REAL,
    cond_alpha_e6_per_c        REAL,
    cond_creep_strain_permille REAL,
    cond_creep_temp_c          REAL,
    cond_weight_n_per_m        REAL,
    cond_breaking_load_kn      REAL,
    normal_span_m              REAL,
    tension_mpa                REAL,
    ref_temp_c                 REAL NOT NULL DEFAULT 0,
    min_temp_c                 REAL NOT NULL DEFAULT -50,
    max_temp_c                 REAL NOT NULL DEFAULT 50,
    short_circuit_temp_c       REAL NOT NULL DEFAULT 100,
    line_height_m              REAL NOT NULL DEFAULT 25,
    normal_wind_n_per_m2       REAL NOT NULL DEFAULT 500,
    high_wind_n_per_m2         REAL NOT NULL DEFAULT 800,
    ice_density_kg_m3          REAL NOT NULL DEFAULT 917.4,
    pi                         REAL NOT NULL DEFAULT 3.1416,
    gravity                    REAL NOT NULL DEFAULT 9.81,
    gust_factor                REAL NOT NULL DEFAULT 1,
    resonance_factor           REAL NOT NULL DEFAULT 0.5,
    drag_factor                REAL NOT NULL DEFAULT 1,
    min_ice_n_per_m            REAL NOT NULL DEFAULT 20,
    max_utilization_percent    REAL NOT NULL DEFAULT 55,
    transposition_case         INTEGER NOT NULL DEFAULT 5,
    created_utc                TEXT NOT NULL,
    modified_utc               TEXT NOT NULL
);
-- Lastfallen 1-15 (arkets rad 23-29 och 31-38). Källorna som text. manual_* båda NULL = ingen
-- manuell last, båda satta = I och Qwc inskrivna för hand.
CREATE TABLE IF NOT EXISTS line_calc_case (
    calc_id                    INTEGER NOT NULL REFERENCES line_calc(id) ON DELETE CASCADE,
    case_id                    INTEGER NOT NULL,
    temp_source                TEXT NOT NULL DEFAULT 'fixed',
    temp_c                     REAL NOT NULL DEFAULT 0,
    name                       TEXT NOT NULL DEFAULT '',
    standard_case              TEXT NOT NULL DEFAULT '',
    clearance_case             TEXT NOT NULL DEFAULT '',
    wind_from_case             INTEGER,
    wind_magnitude_percent     REAL NOT NULL DEFAULT 0,
    pressure_source            TEXT NOT NULL DEFAULT 'fixed',
    char_pressure_n_per_m2     REAL NOT NULL DEFAULT 0,
    ref_height_m               REAL NOT NULL DEFAULT 0,
    pressure_gradient_n_per_m3 REAL NOT NULL DEFAULT 0,
    ice_thickness_mm           REAL NOT NULL DEFAULT 0,
    manual_ice_n_per_m         REAL,
    manual_wind_n_per_m        REAL,
    PRIMARY KEY (calc_id, case_id)
);
-- Vilken linberäkning en rad "Linberäkning ..." i Dokumentation visar: högst en per rad.
CREATE TABLE IF NOT EXISTS doc_line_calc (
    doc_key TEXT PRIMARY KEY NOT NULL,
    calc_id INTEGER NOT NULL REFERENCES line_calc(id) ON DELETE CASCADE
);
CREATE INDEX IF NOT EXISTS doc_line_calc_calc ON doc_line_calc(calc_id);
)sql";

// Steg 4 (user_version 3 -> 4): stolptabellen i fliken Stolptabell före. IF NOT EXISTS som i
// steg 2. Talen är TEXT, så att användarens decimaler bevaras exakt.
inline constexpr std::string_view kStep4 = R"sql(
-- Fliken Stolptabell före: en rad per stolpe i tabellens ordning (position 0, 1, 2 ...),
-- också tomma rader mitt i tabellen.
-- Talen är kanonisk decimaltext (punkt, inga tusentalsavgränsare, användarens decimaler kvar).
-- TEXT-affiniteten gör att SQLite aldrig gör om dem till tal. NULL = tom cell.
CREATE TABLE IF NOT EXISTS pole_before (
    position INTEGER PRIMARY KEY,
    pole     TEXT    NOT NULL DEFAULT '',
    av       TEXT,
    ah       TEXT,
    span_m   TEXT,
    coord_n  TEXT,
    coord_e  TEXT,
    coord_h  TEXT,
    lkl      TEXT    NOT NULL DEFAULT ''
);
)sql";

// Steg 5 (user_version 4 -> 5): Stolptabell efter, automatiskt läge och märkningen av de
// automatiska beräkningarna. IF NOT EXISTS som i steg 2. De automatiska beräkningarna är vanliga
// rader i normal_span och line_calc; auto_calc säger vilka och reserverar deras id.
inline constexpr std::string_view kStep5 = R"sql(
-- Fliken Stolptabell efter: som pole_before, en rad per stolpe i tabellens ordning
-- (position 0, 1, 2 ...), också tomma rader mitt i tabellen. Talen är kanonisk decimaltext.
-- NULL = tom cell.
CREATE TABLE IF NOT EXISTS pole_after (
    position INTEGER PRIMARY KEY,
    pole     TEXT    NOT NULL DEFAULT '',
    av       TEXT,
    ah       TEXT,
    span_m   TEXT,
    coord_n  TEXT,
    coord_e  TEXT,
    coord_h  TEXT,
    lkl      TEXT    NOT NULL DEFAULT ''
);
-- Automatiskt läge per stolptabell: på eller av, och var faslinan och topplinorna börjar och
-- slutar (Stolpplats, '' = inte vald). top_left är Topplinor när topplina höger är Samma.
-- Saknas raden är läget av och inga sträckor valda.
CREATE TABLE IF NOT EXISTS auto_mode (
    stage          TEXT    PRIMARY KEY NOT NULL CHECK (stage IN ('before', 'after')),
    enabled        INTEGER NOT NULL DEFAULT 0 CHECK (enabled IN (0, 1)),
    phase_from     TEXT    NOT NULL DEFAULT '',
    phase_to       TEXT    NOT NULL DEFAULT '',
    top_left_from  TEXT    NOT NULL DEFAULT '',
    top_left_to    TEXT    NOT NULL DEFAULT '',
    top_right_from TEXT    NOT NULL DEFAULT '',
    top_right_to   TEXT    NOT NULL DEFAULT ''
);
-- De automatiska beräkningarna: en rad per skede och lina som någon gång har varit automatisk.
-- span_id och calc_id är id i normal_span och line_calc. De är reserverade för skedet och linan:
-- raderna där finns bara när linan är automatisk och skapas igen med samma id. Ingen främmande
-- nyckel, eftersom raderna tas bort när läget är av. first_row, last_row och issue är sträckan
-- som den senast lästes ur stolptabellen (-1 och felets text när den inte går att använda).
CREATE TABLE IF NOT EXISTS auto_calc (
    stage     TEXT    NOT NULL CHECK (stage IN ('before', 'after')),
    wire      TEXT    NOT NULL CHECK (wire IN ('phase', 'top_left', 'top_right')),
    span_id   INTEGER NOT NULL UNIQUE,
    calc_id   INTEGER NOT NULL UNIQUE,
    first_row INTEGER NOT NULL DEFAULT -1,
    last_row  INTEGER NOT NULL DEFAULT -1,
    issue     TEXT    NOT NULL DEFAULT '',
    PRIMARY KEY (stage, wire)
);
)sql";

// Steg 6 (user_version 5 -> 6): importens rådata, de fyra tabellerna pole_import*. Ett eget steg,
// eftersom projekt med user_version 5 och bara tabellerna i steg 5 redan finns. IF NOT EXISTS som
// i steg 2.
inline constexpr std::string_view kStep6 = R"sql(
-- Den senaste importen av en stolptabell till Stolptabell före: en rad (id = 1) med filens namn
-- (inte sökvägen), bladet, titeln och versionen ("Ver. 6"), tidpunkten (UTC), rubrikområdet,
-- första dataraden och sträckan som importerades. Saknas raden har ingen import gjorts.
CREATE TABLE IF NOT EXISTS pole_import (
    id               INTEGER PRIMARY KEY CHECK (id = 1),
    file_name        TEXT    NOT NULL,
    sheet_name       TEXT    NOT NULL,
    title            TEXT    NOT NULL DEFAULT '',
    version          TEXT    NOT NULL DEFAULT '',
    imported_utc     TEXT    NOT NULL,
    header_first_row INTEGER NOT NULL,
    header_last_row  INTEGER NOT NULL,
    first_data_row   INTEGER NOT NULL,
    from_pole        TEXT    NOT NULL DEFAULT '',
    to_pole          TEXT    NOT NULL DEFAULT ''
);
-- Kolumnerna i den importerade filen: numret (1 = A), bokstäverna, rubriken (rubrikraderna
-- uppifrån med " › " emellan, sammanslagna celler ifyllda) och fältet i Stolptabell före som
-- kolumnen gav, med pole_before-kolumnens namn. NULL för kolumner som inte gav något fält.
CREATE TABLE IF NOT EXISTS pole_import_column (
    col    INTEGER PRIMARY KEY,
    letter TEXT    NOT NULL,
    header TEXT    NOT NULL DEFAULT '',
    field  TEXT    UNIQUE CHECK (field IN ('pole', 'coord_n', 'coord_e', 'coord_h', 'span_m', 'ah', 'av', 'lkl'))
);
-- De importerade raderna: Excels radnummer, platsen i Stolptabell före vid importen (0, 1, 2 ...)
-- och Stolpnr som det blev där.
CREATE TABLE IF NOT EXISTS pole_import_row (
    excel_row INTEGER PRIMARY KEY,
    position  INTEGER NOT NULL UNIQUE,
    pole      TEXT    NOT NULL
);
-- Cellerna på de importerade raderna, alla kolumner som har ett värde. text är värdet som det står
-- i filen: texten med radbrytningar, talet med punkt och alla decimaler, sant/falskt som 1/0 och
-- felet som #N/A. kind är cellens slag.
CREATE TABLE IF NOT EXISTS pole_import_cell (
    excel_row INTEGER NOT NULL REFERENCES pole_import_row(excel_row) ON DELETE CASCADE,
    col       INTEGER NOT NULL REFERENCES pole_import_column(col) ON DELETE CASCADE,
    kind      TEXT    NOT NULL CHECK (kind IN ('text', 'number', 'bool', 'error')),
    text      TEXT    NOT NULL,
    PRIMARY KEY (excel_row, col)
) WITHOUT ROWID;
)sql";

// Steg 7 (user_version 6 -> 7): Av per fas i Stolptabell efter. av är Av Fas1, och av2 och av3
// är Fas2 och Fas3. De befintliga raderna får Av i alla tre faserna, som vid en kopiering från
// Stolptabell före.
inline constexpr std::string_view kStep7 = R"sql(
ALTER TABLE pole_after ADD COLUMN av2 TEXT;
ALTER TABLE pole_after ADD COLUMN av3 TEXT;
UPDATE pole_after SET av2 = av, av3 = av;
)sql";

// Steg 8 (user_version 7 -> 8): radernas id i Stolptabell efter och linhöjderna i fliken
// Linhöjder. row_id är ett tal > 0, unikt i tabellen, som följer raden när rader infogas, raderas
// och ändras. De befintliga raderna får position + 1. ADD COLUMN får ingen CHECK, eftersom SQLite
// prövar den mot de befintliga raderna innan UPDATE har gett dem id.
inline constexpr std::string_view kStep8 = R"sql(
-- Radernas id i Stolptabell efter: ett tal > 0, unikt i tabellen, som följer raden när rader
-- infogas, raderas och ändras, och som linhöjderna hänger på. Det är inget fält i tabellen utan
-- skrivs av Kalkyl (poletable::assignRowIds). De befintliga raderna får position + 1.
ALTER TABLE pole_after ADD COLUMN row_id INTEGER NOT NULL DEFAULT 0;
UPDATE pole_after SET row_id = position + 1;
CREATE UNIQUE INDEX IF NOT EXISTS pole_after_row_id ON pole_after(row_id);
-- Linhöjderna i fliken Linhöjder: en rad per spann mellan två grannrader i Stolptabell efter.
-- row_a och row_b är radernas row_id med row_a < row_b. Värdena är kanonisk decimaltext och NULL
-- när de inte är ifyllda. En rad utan värden tas bort. Ett spann vars rader inte längre är
-- grannar tas bort i samma transaktion som ändringen i efter (pruneLineHeights).
CREATE TABLE IF NOT EXISTS line_height_span (
    row_a    INTEGER NOT NULL CHECK (row_a > 0),
    row_b    INTEGER NOT NULL,
    outer_m  TEXT,
    middle_m TEXT,
    top_m    TEXT,
    PRIMARY KEY (row_a, row_b),
    CHECK (row_a < row_b)
) WITHOUT ROWID;
-- Topplinans Av per rad i Stolptabell efter (row_id), kanonisk decimaltext skriven av användaren.
CREATE TABLE IF NOT EXISTS line_height_pole (
    row_id INTEGER PRIMARY KEY CHECK (row_id > 0),
    top_av TEXT NOT NULL
);
)sql";

// Steg 9 (user_version 8 -> 9): Koordinat Z FAS2 i Stolptabell efter. coord_z_fas2 är kanonisk
// decimaltext, NULL = tom cell. Kolumnen finns bara i pole_after, och de befintliga raderna får NULL.
inline constexpr std::string_view kStep9 = R"sql(
ALTER TABLE pole_after ADD COLUMN coord_z_fas2 TEXT;
)sql";

// Steg 10 (user_version 9 -> 10): sammanslagningens indata. clash_settings har de gemensamma
// värdena (en rad) och clash_pole det per stolpe, på radens id i Stolptabell efter. Båda tabellerna
// börjar tomma, och inget befintligt data rörs.
inline constexpr std::string_view kStep10 = R"sql(
-- Sammanslagningens gemensamma indata: en rad (id = 1). Talen är kanonisk decimaltext och NULL när
-- de inte är ifyllda. Saknas raden gäller förvalen: läget Ny, ingen spänningsnivå, tomma fält och
-- kryssrutan av.
CREATE TABLE IF NOT EXISTS clash_settings (
    id         INTEGER PRIMARY KEY CHECK (id = 1),
    mode       TEXT    NOT NULL DEFAULT 'new' CHECK (mode IN ('excel', 'new')),
    voltage_kv TEXT    CHECK (voltage_kv IS NULL OR voltage_kv IN ('72.5', '145', '170', '245', '420')),
    holder_m   TEXT,
    holder_kg  TEXT,
    bundle_h_m TEXT,
    bundle_v_m TEXT,
    same_swing INTEGER NOT NULL DEFAULT 0 CHECK (same_swing IN (0, 1))
);
-- Sammanslagningens indata per rad i Stolptabell efter (pole_after.row_id), skrivna av användaren.
-- Geometrin är meter relativt FAS2, kedjan per fas. Talen är kanonisk decimaltext, NULL = tomt.
-- En rad tas bort i samma transaktion som raden i efter tas bort eller töms (pruneClashPoles), och
-- Kopiera från Stolptabell före… tömmer tabellen. Topplinans Av ligger i line_height_pole.
CREATE TABLE IF NOT EXISTS clash_pole (
    row_id    INTEGER PRIMARY KEY CHECK (row_id > 0),
    chain     TEXT    NOT NULL DEFAULT 'suspension' CHECK (chain IN ('suspension', 'tension')),
    pole_type TEXT    NOT NULL DEFAULT '',
    fas1_x    TEXT, fas1_z    TEXT, fas3_x    TEXT, fas3_z    TEXT,
    top1_x    TEXT, top1_z    TEXT, top2_x    TEXT, top2_z    TEXT,
    extra_kg  TEXT,
    chain1_m  TEXT, chain2_m  TEXT, chain3_m  TEXT,
    chain1_kg TEXT, chain2_kg TEXT, chain3_kg TEXT
);
)sql";

// Steg 11 (user_version 10 -> 11): topplinehållarens längd och vikt och kryssrutan "hängkedjan har
// linans utslag" flyttar från clash_settings till clash_pole, eftersom de gäller per stolpe. De
// gemensamma värdena kopieras till varje befintlig post, så att inget går förlorat, och kolumnerna
// tas sedan bort ur clash_settings. ADD COLUMN har ingen CHECK (SQLite prövar den mot gamla rader).
inline constexpr std::string_view kStep11 = R"sql(
ALTER TABLE clash_pole ADD COLUMN holder_m TEXT;
ALTER TABLE clash_pole ADD COLUMN holder_kg TEXT;
ALTER TABLE clash_pole ADD COLUMN same_swing INTEGER NOT NULL DEFAULT 0;
UPDATE clash_pole SET
    holder_m   = (SELECT holder_m FROM clash_settings WHERE id = 1),
    holder_kg  = (SELECT holder_kg FROM clash_settings WHERE id = 1),
    same_swing = COALESCE((SELECT same_swing FROM clash_settings WHERE id = 1), 0);
ALTER TABLE clash_settings DROP COLUMN holder_m;
ALTER TABLE clash_settings DROP COLUMN holder_kg;
ALTER TABLE clash_settings DROP COLUMN same_swing;
)sql";

// Steg 12 (user_version 11 -> 12): egna värden i sammanslagningen. clash_pole får eget Av per fas,
// eget topplinans Av och kryssrutan "topplinans Av = Av FAS2" (NULL och 0 = länkat, som förut), och
// clash_span har egna linhöjder per spann på de två radernas id (som line_height_span). Inget
// befintligt data rörs: topplinans Av i line_height_pole står kvar och blir det länkade värdet.
inline constexpr std::string_view kStep12 = R"sql(
ALTER TABLE clash_pole ADD COLUMN av1_m TEXT;
ALTER TABLE clash_pole ADD COLUMN av2_m TEXT;
ALTER TABLE clash_pole ADD COLUMN av3_m TEXT;
ALTER TABLE clash_pole ADD COLUMN top_av_m TEXT;
ALTER TABLE clash_pole ADD COLUMN top_av_fas2 INTEGER NOT NULL DEFAULT 0;
CREATE TABLE IF NOT EXISTS clash_span (
    row_a     INTEGER NOT NULL CHECK (row_a > 0),
    row_b     INTEGER NOT NULL,
    phase_h_m TEXT,
    top_h_m   TEXT,
    PRIMARY KEY (row_a, row_b),
    CHECK (row_a < row_b)
) WITHOUT ROWID;
)sql";

// Steg 13 (user_version 12 -> 13): Lokal islast (arket Lokal islast i Linberäkning.xlsm), en rad per
// beräkning. En automatisk beräkning gäller spannet mellan raderna row_a < row_b i Stolptabell efter
// (pole_after.row_id), en per spann; den tas bort när raderna inte längre är grannar (pruneLocalIceCalcs)
// och när Kopiera från Stolptabell före ersätter raderna. En manuell har inga rader och pekar på
// line_calc.id utan främmande nyckel (automatiska linberäkningar återskapas med samma id); NULL = ingen
// vald. De sju talen är användarens egna värden som kanonisk decimaltext, NULL = källan eller förvalet
// gäller. Resultatet sparas inte. Tabellen börjar tom.
inline constexpr std::string_view kStep13 = R"sql(
CREATE TABLE IF NOT EXISTS local_ice_calc (
    id             INTEGER PRIMARY KEY,
    kind           TEXT    NOT NULL CHECK (kind IN ('automatic', 'manual')),
    row_a          INTEGER,
    row_b          INTEGER,
    line_calc_id   INTEGER,
    mode           TEXT    NOT NULL DEFAULT 'new' CHECK (mode IN ('excel', 'new')),
    note           TEXT    NOT NULL DEFAULT '',
    chain_length_m TEXT,
    chain_mass_kg  TEXT,
    min_span_m     TEXT,
    max_span_m     TEXT,
    step_m         TEXT,
    ice_n_per_m    TEXT,
    span_count     TEXT,
    span_count_from_normal_span INTEGER NOT NULL DEFAULT 0 CHECK (span_count_from_normal_span IN (0, 1)),
    created_utc    TEXT    NOT NULL,
    modified_utc   TEXT    NOT NULL,
    CHECK ((kind = 'automatic' AND row_a > 0 AND row_a < row_b AND line_calc_id IS NULL)
        OR (kind = 'manual' AND row_a IS NULL AND row_b IS NULL AND span_count_from_normal_span = 0))
);
CREATE UNIQUE INDEX IF NOT EXISTS local_ice_calc_span ON local_ice_calc(row_a, row_b);
)sql";

// Steg 14 (user_version 13 -> 14): kopplingen till PoleMate (AppLink). polemate_link har högst en rad
// (id = 1): PoleMate-projektets namn, nyckelprefixet för lager och ledning, koordinatsystemet, om kartan
// redan zoomats, synkens revision och tiderna. polemate_object är bokföringen per objekt i PoleMate
// (nyckel, roll, signatur, profilens och skuggningens läge). Roll är fri text, så att nya roller inte
// kräver någon migrering. Båda tabellerna börjar tomma.
inline constexpr std::string_view kStep14 = R"sql(
CREATE TABLE IF NOT EXISTS polemate_link (
    id           INTEGER PRIMARY KEY CHECK (id = 1),
    project_name TEXT    NOT NULL,
    key_prefix   TEXT    NOT NULL,
    crs          INTEGER NOT NULL DEFAULT 3006,
    zoomed       INTEGER NOT NULL DEFAULT 0 CHECK (zoomed IN (0, 1)),
    revision     INTEGER NOT NULL DEFAULT 0 CHECK (revision >= 0),
    linked_utc   TEXT    NOT NULL,
    synced_utc   TEXT
);
CREATE TABLE IF NOT EXISTS polemate_object (
    key         TEXT PRIMARY KEY,
    role        TEXT NOT NULL,
    signature   TEXT NOT NULL DEFAULT '',
    profile     TEXT NOT NULL DEFAULT 'none' CHECK (profile IN ('none', 'requested', 'ready')),
    point_cloud TEXT NOT NULL DEFAULT 'none'
        CHECK (point_cloud IN ('none', 'requested', 'ready', 'failed', 'license_missing', 'no_point_clouds')),
    synced_utc  TEXT
) WITHOUT ROWID;
)sql";

// Steg 15 (user_version 14 -> 15): Koordinat Z mark i Stolptabell efter kan vara hämtad från PoleMate.
// z_mark_source är 'polemate' då och NULL annars (PoleRow::zMarkPoleMate). Kolumnen finns bara i
// pole_after, och de befintliga raderna får NULL. ADD COLUMN har ingen CHECK.
inline constexpr std::string_view kStep15 = R"sql(
ALTER TABLE pole_after ADD COLUMN z_mark_source TEXT;
)sql";

} // namespace kalkyl::projectdb::dev
