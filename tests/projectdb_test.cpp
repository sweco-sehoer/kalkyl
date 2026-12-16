// Headless-test för projektdatabasen. Allt sker i en egen temporär mapp med åäö i namnet och
// en egen arbetsmapp, aldrig i användarens riktiga data. Sist lämnas ett provprojekt kvar i
// KALKYL_PROV_DIR åt röktestet. Felkoden är antalet misslyckade kontroller.
#include <process.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

#include "anCalc/normal_span.h"
#include "conductor/conductor.h"
#include "db/database.h"
#include "lineCalc/load_cases.h"
#include "platform/files.h"
#include "platform/lock_file.h"
#include "platform/system.h"
#include "platform/text.h"
#include "poleTable/pole_table.h"
#include "projectdb/dev_migration.h"
#include "projectdb/project_data.h"
#include "projectdb/project_db.h"

using namespace kalkyl;
using core::ErrorCode;
namespace fs = std::filesystem;

namespace {

int g_failures = 0;

// Räknar ett misslyckande och skriver var det hände.
void report(bool ok, const char* expr, const char* file, int line)
{
    if (ok)
        return;
    ++g_failures;
    std::cerr << file << ":" << line << ": CHECK misslyckades: " << expr << std::endl;
}
#define CHECK(cond) report(static_cast<bool>(cond), #cond, __FILE__, __LINE__)

std::string g_share;   // mappen med projektfilerna (åäö i namnet)
std::string g_work;    // arbetskopiornas mapp

// Fogar ihop mapp och namn till en UTF-8-sökväg.
std::string join(const std::string& dir, const std::string& name)
{
    return platform::pathToUtf8(platform::pathFromUtf8(dir) / platform::pathFromUtf8(name));
}

bool exists(const std::string& path)
{
    std::error_code ec;
    return fs::exists(platform::pathFromUtf8(path), ec);
}

// Namnen på filerna i en mapp.
std::vector<std::string> listNames(const std::string& dir)
{
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(platform::pathFromUtf8(dir), ec))
        names.push_back(platform::pathToUtf8(entry.path().filename()));
    return names;
}

// Antal filer i en mapp vars namn börjar med prefixet.
int countStartingWith(const std::string& dir, const std::string& prefix)
{
    int n = 0;
    for (const std::string& name : listNames(dir))
        if (name.rfind(prefix, 0) == 0)
            ++n;
    return n;
}

// Standardinställningar för ett test, med den egna arbetsmappen.
projectdb::OpenOptions options(projectdb::Access access = projectdb::Access::ReadWrite)
{
    projectdb::OpenOptions o;
    o.access = access;
    o.workDir = g_work;
    return o;
}

// Skriver en textfil.
void writeText(const std::string& path, const std::string& text)
{
    std::ofstream out(platform::pathFromUtf8(path), std::ios::binary);
    out << text;
}

// Skapar ett projekt och stänger det direkt, så att filen ligger kvar utan lås.
bool makeProject(const std::string& path, const std::string& name)
{
    auto p = projectdb::ProjectDb::create(path, name, options());
    CHECK(p.ok());
    if (!p.ok())
        return false;
    p.value().close();
    return true;
}

// Läser ett heltal ur en SQL-fråga mot en fil, öppnad direkt och skrivskyddat.
std::int64_t scalar(const std::string& path, const std::string& sql)
{
    db::OpenOptions o;
    o.readOnly = true;
    auto d = db::Database::open(path, o);
    CHECK(d.ok());
    if (!d.ok())
        return -1;
    auto stmt = d.value().prepare(sql);
    CHECK(stmt.ok());
    if (!stmt.ok())
        return -1;
    auto row = stmt.value().step();
    CHECK(row.ok() && row.value());
    return row.ok() && row.value() ? stmt.value().integer(0) : -1;
}

// create ger en fil med rätt id och version, open läser samma uppgifter, och låsfilen följer
// projektets öppna tid.
void testCreateAndOpen()
{
    const std::string path = projectdb::withExtension(join(g_share, "Ny ledning"));
    CHECK(path == join(g_share, "Ny ledning.kalkyl"));
    auto created = projectdb::ProjectDb::create(path, "Ny ledning", options());
    CHECK(created.ok());
    if (!created.ok()) {
        std::cerr << created.error().message << " / " << created.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = created.value();
    CHECK(p.path() == path);
    CHECK(p.info().name == "Ny ledning");
    CHECK(p.info().createdWith.rfind("Kalkyl ", 0) == 0);
    CHECK(!p.info().createdUtc.empty());
    CHECK(p.access() == projectdb::Access::ReadWrite);
    CHECK(!p.lockedBy().has_value());
    CHECK(p.created());
    CHECK(exists(path));
    CHECK(exists(path + ".lock"));
    CHECK(scalar(path, "PRAGMA application_id") == static_cast<std::int64_t>(projectdb::kApplicationId));
    CHECK(scalar(path, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(scalar(path, "SELECT count(*) FROM project WHERE id = 1") == 1);
    CHECK(countStartingWith(g_share, "~") == 0);
    p.close();
    CHECK(!exists(path + ".lock"));
    CHECK(listNames(g_work).empty());

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok())
        return;
    CHECK(opened.value().info().name == "Ny ledning");
    CHECK(!opened.value().created());
    CHECK(opened.value().info().createdUtc == p.info().createdUtc);
    CHECK(opened.value().info().createdWith == p.info().createdWith);
    CHECK(opened.value().path() == path);
    auto q = opened.value().local().prepare("SELECT name FROM project");
    CHECK(q.ok());
}

// Låset: en andra ReadWrite-öppning ger Locked, ReadOnly fungerar och ger lockedBy, och efter
// close går det att öppna igen. Create mot en befintlig fil ger AlreadyExists utan att röra låset.
void testLocking()
{
    const std::string path = join(g_share, "Lås åäö.kalkyl");
    CHECK(makeProject(path, "Lås"));

    auto first = projectdb::ProjectDb::open(path, options());
    CHECK(first.ok());
    if (!first.ok())
        return;
    CHECK(exists(path + ".lock"));

    // Samma process håller låset, så öppningen väntar 2 s innan den ger upp.
    auto second = projectdb::ProjectDb::open(path, options());
    CHECK(!second.ok() && second.error().code == ErrorCode::Locked);
    if (!second.ok()) {
        CHECK(second.error().message.rfind("Projektet är öppnat av ", 0) == 0);
        CHECK(second.error().message.find(platform::userName()) != std::string::npos);
    }
    CHECK(exists(path + ".lock"));

    auto readOnly = projectdb::ProjectDb::open(path, options(projectdb::Access::ReadOnly));
    CHECK(readOnly.ok());
    if (readOnly.ok()) {
        CHECK(readOnly.value().access() == projectdb::Access::ReadOnly);
        CHECK(readOnly.value().lockedBy().has_value());
        if (readOnly.value().lockedBy())
            CHECK(readOnly.value().lockedBy()->user == platform::userName());
        CHECK(readOnly.value().info().name == "Lås");
        auto snap = readOnly.value().snapshot();
        CHECK(!snap.ok() && snap.error().code == ErrorCode::AccessDenied);
        readOnly.value().close();
        CHECK(exists(path + ".lock"));
    }

    auto again = projectdb::ProjectDb::create(path, "Annat", options());
    CHECK(!again.ok() && again.error().code == ErrorCode::AlreadyExists);
    CHECK(exists(path + ".lock"));

    first.value().close();
    CHECK(!exists(path + ".lock"));
    CHECK(listNames(g_work).empty());

    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
}

// Egen lås: en återöppning direkt efter ett släpp i bakgrunden väntar ut släppet och lyckas.
void testOwnLockWait()
{
    const std::string path = join(g_share, "Egen.kalkyl");
    CHECK(makeProject(path, "Egen"));
    for (int i = 0; i < 3; ++i) {
        auto p = projectdb::ProjectDb::open(path, options());
        CHECK(p.ok());
        if (!p.ok())
            return;
        p.value().close(projectdb::ProjectDb::CloseMode::Background);
    }
}

// Sparning: snapshot, publish och published, med nytt innehåll i originalet och utan kvarglömda
// temporära filer. En andra sparning efter published får ingen Conflict.
void testSnapshotPublish()
{
    const std::string path = join(g_share, "Spara.kalkyl");
    auto created = projectdb::ProjectDb::create(path, "Spara", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();

    CHECK(p.local().exec("CREATE TABLE t(a INTEGER); INSERT INTO t VALUES(7);").ok());
    CHECK(scalar(path, "SELECT count(*) FROM sqlite_master WHERE name = 't'") == 0);

    auto snap = p.snapshot();
    CHECK(snap.ok());
    if (!snap.ok())
        return;
    CHECK(exists(snap.value().localFile));
    CHECK(snap.value().target == path);
    CHECK(snap.value().replace);
    auto stamp = projectdb::ProjectDb::publish(snap.value(), std::stop_token{});
    CHECK(stamp.ok());
    if (!stamp.ok()) {
        std::cerr << stamp.error().message << " / " << stamp.error().detail << std::endl;
        return;
    }
    p.published(snap.value(), stamp.value());
    CHECK(!exists(snap.value().localFile));
    CHECK(countStartingWith(g_share, "~") == 0);
    CHECK(scalar(path, "SELECT a FROM t") == 7);
    CHECK(scalar(path, "PRAGMA application_id") == static_cast<std::int64_t>(projectdb::kApplicationId));
    auto onDisk = platform::stamp(path);
    CHECK(onDisk.ok() && onDisk.value() == stamp.value());

    CHECK(p.local().exec("INSERT INTO t VALUES(8);").ok());
    auto snap2 = p.snapshot();
    CHECK(snap2.ok());
    if (!snap2.ok())
        return;
    auto stamp2 = projectdb::ProjectDb::publish(snap2.value(), std::stop_token{});
    CHECK(stamp2.ok());
    if (stamp2.ok())
        p.published(snap2.value(), stamp2.value());
    CHECK(scalar(path, "SELECT count(*) FROM t") == 2);
}

// Konflikt: en extern ändring av originalet följd av publish ger Conflict och ingen ersättning.
void testConflict()
{
    const std::string path = join(g_share, "Konflikt.kalkyl");
    auto created = projectdb::ProjectDb::create(path, "Konflikt", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    auto snap = p.snapshot();
    CHECK(snap.ok());
    if (!snap.ok())
        return;

    const auto before = platform::stamp(path);
    CHECK(before.ok());
    {
        std::ofstream out(platform::pathFromUtf8(path), std::ios::binary | std::ios::app);
        out << "x";
    }
    const auto changed = platform::stamp(path);
    CHECK(changed.ok() && before.ok() && !(changed.value() == before.value()));

    auto stamp = projectdb::ProjectDb::publish(snap.value(), std::stop_token{});
    CHECK(!stamp.ok() && stamp.error().code == ErrorCode::Conflict);
    CHECK(countStartingWith(g_share, "~") == 0);
    const auto after = platform::stamp(path);
    CHECK(after.ok() && changed.ok() && after.value() == changed.value());
    (void)platform::removeFile(snap.value().localFile);
}

// Efter ett fel som kommer efter att låset tagits ska låset vara släppt och arbetsmappen tom.
void checkCleanAfterFailure(const std::string& path)
{
    CHECK(!exists(path + ".lock"));
    CHECK(listNames(g_work).empty());
}

// Felaktiga filer: TooNew, en vanlig SQLite-fil och en textfil. Alla städar efter sig.
void testBadFiles()
{
    const std::string good = join(g_share, "God.kalkyl");
    CHECK(makeProject(good, "God"));

    const std::string tooNew = join(g_share, "För ny.kalkyl");
    std::error_code ec;
    fs::copy_file(platform::pathFromUtf8(good), platform::pathFromUtf8(tooNew), ec);
    CHECK(!ec);
    {
        auto d = db::Database::open(tooNew, db::OpenOptions{});
        CHECK(d.ok());
        if (d.ok())
            CHECK(d.value().exec("PRAGMA user_version = 99").ok());
    }
    auto r1 = projectdb::ProjectDb::open(tooNew, options());
    CHECK(!r1.ok() && r1.error().code == ErrorCode::TooNew);
    checkCleanAfterFailure(tooNew);

    const std::string plain = join(g_share, "Vanlig.kalkyl");
    {
        db::OpenOptions o;
        o.mode = db::OpenMode::CreateNew;
        auto d = db::Database::open(plain, o);
        CHECK(d.ok());
        if (d.ok())
            CHECK(d.value().exec("CREATE TABLE x(a INTEGER)").ok());
    }
    auto r2 = projectdb::ProjectDb::open(plain, options());
    CHECK(!r2.ok() && r2.error().code == ErrorCode::WrongApplication);
    if (!r2.ok())
        CHECK(r2.error().message.rfind("Filen är inte ett Kalkylprojekt:", 0) == 0);
    checkCleanAfterFailure(plain);

    const std::string text = join(g_share, "Text.kalkyl");
    writeText(text, "det här är bara text och inte en databas, men tillräckligt lång för en sidhuvud");
    auto r3 = projectdb::ProjectDb::open(text, options());
    CHECK(!r3.ok() && r3.error().code == ErrorCode::NotADatabase);
    checkCleanAfterFailure(text);
}

// Saknade filer och mappar, och en stop-token som redan är begärd.
void testMissingAndCancelled()
{
    const std::string missing = join(g_share, "Saknas.kalkyl");
    auto r1 = projectdb::ProjectDb::open(missing, options());
    CHECK(!r1.ok() && r1.error().code == ErrorCode::NotFound);

    const std::string noFolder = join(join(g_share, "mapp som saknas"), "X.kalkyl");
    auto r2 = projectdb::ProjectDb::create(noFolder, "X", options());
    CHECK(!r2.ok() && r2.error().code == ErrorCode::NotFound);

    const std::string good = join(g_share, "Avbryt.kalkyl");
    CHECK(makeProject(good, "Avbryt"));
    std::stop_source source;
    source.request_stop();
    projectdb::OpenOptions o = options();
    o.stop = source.get_token();
    auto r3 = projectdb::ProjectDb::open(good, o);
    CHECK(!r3.ok() && r3.error().code == ErrorCode::Cancelled);
    checkCleanAfterFailure(good);

    const std::string fresh = join(g_share, "Avbruten ny.kalkyl");
    auto r4 = projectdb::ProjectDb::create(fresh, "Avbruten", o);
    CHECK(!r4.ok() && r4.error().code == ErrorCode::Cancelled);
    CHECK(!exists(fresh));
    checkCleanAfterFailure(fresh);
}

// cleanWorkDir tar bort lösa filer men lämnar en fil som en annan anslutning har öppen.
void testCleanWorkDir()
{
    const std::string dir = join(g_share, "arbete städ");
    CHECK(platform::ensureDirectory(dir).ok());
    writeText(join(dir, "lös.kalkyl"), "x");
    writeText(join(dir, "lös.snap"), "x");
    const std::string held = join(dir, "öppen.kalkyl");
    db::OpenOptions o;
    o.mode = db::OpenMode::CreateNew;
    o.exclusive = true;
    auto d = db::Database::open(held, o);
    CHECK(d.ok());
    CHECK(d.ok() && d.value().exec("CREATE TABLE x(a INTEGER)").ok());

    projectdb::cleanWorkDir(dir);
    CHECK(!exists(join(dir, "lös.kalkyl")));
    CHECK(!exists(join(dir, "lös.snap")));
    CHECK(exists(held));
    if (d.ok())
        d.value().close();
    projectdb::cleanWorkDir(dir);
    CHECK(!exists(held));
    projectdb::cleanWorkDir(join(dir, "finns inte"));   // får inte krascha
}

// withExtension lägger bara till ändelsen när den saknas.
void testWithExtension()
{
    CHECK(projectdb::withExtension("a") == "a.kalkyl");
    CHECK(projectdb::withExtension("a.kalkyl") == "a.kalkyl");
    CHECK(projectdb::withExtension(join(g_share, "Åsa Öberg")) == join(g_share, "Åsa Öberg") + ".kalkyl");
}

// CURLEW-linan ur startdatan.
conductor::Conductor curlew()
{
    conductor::Conductor c;
    c.name = "593 mm² FeAl CURLEW";
    c.type = "FeAl CURLEW";
    c.areaMm2 = 593;
    c.diameterMm = 31.7;
    c.eInitialMpa = 52000;
    c.ePermanentMpa = 72000;
    c.eInitialLimitMpa = 120;
    c.eivConstant = 90;
    c.alphaE6PerC = 19;
    c.creepStrainPermille = 0.4;
    c.creepTempC = 21;
    c.weightNPerM = 19.6;
    c.breakingLoadKn = 165;
    return c;
}

// En annan giltig lina, med ett annat namn och andra värden.
conductor::Conductor otherConductor()
{
    conductor::Conductor c = curlew();
    c.name = "Annan lina";
    c.type = "Al";
    c.areaMm2 = 100;
    c.diameterMm = 12.5;
    return c;
}

// Namnet med ASCII-versalerna omvandlade till gemener. Övriga tecken lämnas orörda.
std::string lowerAscii(std::string text)
{
    for (char& ch : text)
        if (ch >= 'A' && ch <= 'Z')
            ch = static_cast<char>(ch - 'A' + 'a');
    return text;
}

// Exempel C ur planen: P0 till P3 med spannlängderna 250, 300, 200 och 400 och H 10, 20, 15, 30.
std::vector<ancalc::SpanPole> exampleC()
{
    return {{"P0", 250.0, 10.0}, {"P1", 300.0, 20.0}, {"P2", 200.0, 15.0}, {"P3", 400.0, 30.0}};
}

// Exempel B ur planen: P0 med 999 och därefter 100 (5 st), 400 och 100 (5 st), utan H.
std::vector<ancalc::SpanPole> exampleB()
{
    std::vector<ancalc::SpanPole> poles;
    poles.push_back({"P0", 999.0, std::nullopt});
    const double lengths[] = {100, 100, 100, 100, 100, 400, 100, 100, 100, 100, 100};
    int n = 1;
    for (double length : lengths)
        poles.push_back({"P" + std::to_string(n++), length, std::nullopt});
    return poles;
}

// Antal rader som en SQL-fråga ger i första kolumnen, mot arbetskopian.
std::int64_t countIn(projectdb::ProjectDb& p, const std::string& sql)
{
    auto stmt = p.local().prepare(sql);
    CHECK(stmt.ok());
    if (!stmt.ok())
        return -1;
    auto row = stmt.value().step();
    CHECK(row.ok() && row.value());
    return row.ok() && row.value() ? stmt.value().integer(0) : -1;
}

// Varje linnamn på linraderna i doc_value finns i project_conductor, och varje lina i
// project_conductor används av en linrad.
void checkConductorsConsistent(projectdb::ProjectDb& p)
{
    CHECK(countIn(p, R"sql(SELECT count(*) FROM doc_value
        WHERE key IN ('phase_conductor', 'top_conductor_left', 'top_conductor_right')
          AND value <> '' AND value <> 'Samma'
          AND value NOT IN (SELECT name FROM project_conductor))sql") == 0);
    CHECK(countIn(p, R"sql(SELECT count(*) FROM project_conductor
        WHERE name NOT IN (SELECT value FROM doc_value
                            WHERE key IN ('phase_conductor', 'top_conductor_left', 'top_conductor_right')))sql") == 0);
}

// Sparar projektet: bild, publicering och bekräftelse. Svarar sant när det gick.
bool publishNow(projectdb::ProjectDb& p)
{
    auto snap = p.snapshot();
    CHECK(snap.ok());
    if (!snap.ok())
        return false;
    auto stamp = projectdb::ProjectDb::publish(snap.value(), std::stop_token{});
    CHECK(stamp.ok());
    if (!stamp.ok())
        return false;
    p.published(snap.value(), stamp.value());
    return true;
}

// Ett fullständigt per stolpe-indata för raden med id row, med typen som skiljer posterna åt.
clashcalc::StoredPole fullClashPole(std::int64_t row, const char* type = "Portal")
{
    clashcalc::StoredPole s;
    s.rowId = row;
    s.chain = clashcalc::Chain::Tension;
    s.poleType = type;
    s.phase1X = "-3.5";
    s.phase1Z = "0.25";
    s.phase3X = "3.5";
    s.phase3Z = "0";
    s.top1X = "-2.1";
    s.top1Z = "4.5";
    s.top2X = "2.1";
    s.top2Z = "4.5";
    s.extraWeightKg = "12";
    s.chainLengthM = {"2.1", "2.2", "2.3"};
    s.chainWeightKg = {"30", "31", "32"};
    s.topHolderLengthM = "1.5";
    s.topHolderWeightKg = "120";
    s.sameSwingAsConductor = true;
    s.avM = {"270.5", "271", "-1.5"};
    s.topAvM = "265.90";
    s.topAvFromFas2 = true;
    return s;
}

// Det gemensamma indatat med alla fält ifyllda.
clashcalc::StoredSettings fullClashSettings()
{
    clashcalc::StoredSettings s;
    s.mode = clashcalc::CalcMode::Excel;
    s.voltageKv = "245";
    s.bundleHorizontalM = "0.4";
    s.bundleVerticalM = "0.6";
    return s;
}

// SQL-frågan som räknar de tjugofem tabellerna i schemat.
const char* const kSchemaTablesSql =
    "SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name IN ('project', "
    "'project_conductor', 'doc_value', 'normal_span', 'normal_span_pole', 'doc_normal_span', "
    "'line_calc', 'line_calc_case', 'doc_line_calc', 'pole_before', 'pole_after', 'auto_mode', "
    "'auto_calc', 'pole_import', 'pole_import_column', 'pole_import_row', 'pole_import_cell', "
    "'line_height_span', 'line_height_pole', 'clash_settings', 'clash_pole', 'clash_span', 'local_ice_calc', 'polemate_link', 'polemate_object')";

// Ett nytt projekt har alla tjugofem tabellerna i schemat.
void testSchemaTables()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Tabeller.kalkyl"), "Tabeller", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    CHECK(countIn(created.value(), kSchemaTablesSql) == 25);
    CHECK(countIn(created.value(), "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
}

// Skapar en projektfil med bara tabellen project, som i v0.1.0, och angiven user_version.
// Raden har namnet åäö-Gammal, så att migreringstestet kan se att den finns kvar.
bool writeV010Project(const std::string& path, int userVersion)
{
    db::OpenOptions o;
    o.mode = db::OpenMode::CreateNew;
    auto d = db::Database::open(path, o);
    CHECK(d.ok());
    if (!d.ok())
        return false;
    const std::string sql =
        "PRAGMA application_id = " + std::to_string(projectdb::kApplicationId) +
        "; PRAGMA user_version = " + std::to_string(userVersion) + "; "
        "CREATE TABLE project (id INTEGER PRIMARY KEY CHECK (id = 1), name TEXT NOT NULL, "
        "created_utc TEXT NOT NULL, created_with TEXT NOT NULL); "
        "INSERT INTO project VALUES (1, 'åäö-Gammal', '2026-11-23T12:00:00Z', 'Kalkyl 0.1.0');";
    const bool ok = d.value().exec(sql).ok();
    CHECK(ok);
    return ok;
}

// Ett projekt från v0.1.0 (user_version 1) migreras: projektraden finns kvar, de nya tabellerna
// finns, data kan sparas och originalet har user_version 2 efter publicering och ny öppning.
void testMigrateFromV010()
{
    const std::string path = join(g_share, "Från 0.1.0.kalkyl");
    if (!writeV010Project(path, 1))
        return;
    {
        auto opened = projectdb::ProjectDb::open(path, options());
        CHECK(opened.ok());
        if (!opened.ok())
            return;
        projectdb::ProjectDb& p = opened.value();
        CHECK(p.info().name == "åäö-Gammal");
        CHECK(p.info().createdUtc == "2026-11-23T12:00:00Z");
        CHECK(p.info().createdWith == "Kalkyl 0.1.0");
        CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
        CHECK(countIn(p, kSchemaTablesSql) == 25);
        CHECK(projectdb::setDocValue(p, {"temp_max", "45", "Migrerad"}).ok());
        CHECK(publishNow(p));
        p.close();
    }
    CHECK(scalar(path, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(scalar(path, "SELECT count(*) FROM project WHERE name = 'åäö-Gammal'") == 1);
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    auto values = projectdb::docValues(reopened.value());
    CHECK(values.ok() && values.value().size() == 1);
    if (values.ok() && values.value().size() == 1)
        CHECK(values.value()[0].reference == "Migrerad");
}

// En fil med aktuell user_version men utan de nya tabellerna (skadad) vägras med texten,
// och varken lås eller arbetskopia blir kvar.
void testMissingTablesRejected()
{
    const std::string path = join(g_share, "Saknar tabeller.kalkyl");
    if (!writeV010Project(path, projectdb::kSchemaVersion))
        return;
    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(!opened.ok() && opened.error().code == ErrorCode::NotADatabase);
    if (!opened.ok()) {
        const std::string start = "Projektfilen saknar delar som den här versionen av Kalkyl behöver.";
        CHECK(opened.error().message.rfind(start, 0) == 0);
        CHECK(opened.error().message.size() > path.size() &&
              opened.error().message.compare(opened.error().message.size() - path.size(), path.size(),
                                             path) == 0);
        CHECK(opened.error().message.find(std::string(1, char{10}) + path) != std::string::npos);
    }
    checkCleanAfterFailure(path);
}

// Dokumentationens värden: sätta, ersätta och ta bort, ändringsräknaren och att värdena
// finns kvar i originalet efter publicering och ny öppning.
void testDocValues()
{
    const std::string path = join(g_share, "Dokumentation.kalkyl");
    auto created = projectdb::ProjectDb::create(path, "Dokumentation", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    CHECK(!p.isModified());

    CHECK(projectdb::setDocValue(p, {"temp_max", "45", "Källa åäö"}).ok());
    CHECK(p.isModified());
    CHECK(projectdb::setDocValue(p, {"tension_phase", "50", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_max", "60", "Ny källa åäö"}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_min", "-25", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_min", "", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"", "x", ""}).error().code == ErrorCode::Invalid);

    auto values = projectdb::docValues(p);
    CHECK(values.ok());
    if (values.ok()) {
        CHECK(values.value().size() == 2);
        if (values.value().size() == 2) {
            CHECK(values.value()[0].key == "temp_max");
            CHECK(values.value()[0].value == "60");
            CHECK(values.value()[0].reference == "Ny källa åäö");
            CHECK(values.value()[1].key == "tension_phase");
            CHECK(values.value()[1].value == "50");
        }
    }

    CHECK(publishNow(p));
    CHECK(!p.isModified());
    p.close();

    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    auto again = projectdb::docValues(reopened.value());
    CHECK(again.ok() && again.value().size() == 2);
    if (again.ok() && again.value().size() == 2)
        CHECK(again.value()[0].reference == "Ny källa åäö");
}

// Projektnamn och Projektnummer (gruppen Projekt i Dokumentation): nycklarna, tur och retur med
// referens genom publicering och ny öppning, inledande nollor som text, tomt värde med referens,
// och att båda tomma tar bort raden. Schemat är oförändrat (steg 14, 25 tabeller).
void testProjectKeys()
{
    CHECK(projectdb::kProjectNameKey == "project_name");
    CHECK(projectdb::kProjectNumberKey == "project_number");
    const std::string path = join(g_share, "Projektnamn.kalkyl");
    auto created = projectdb::ProjectDb::create(path, "Projektnamn", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kProjectNameKey), "Luftledning åäö 379–380", "Offert åäö"}).ok());
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kProjectNumberKey), "007", "Uppdrag 1"}).ok());
    CHECK(publishNow(p));
    p.close();

    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    projectdb::ProjectDb& q = reopened.value();
    auto values = projectdb::docValues(q);
    CHECK(values.ok() && values.value().size() == 2);
    if (values.ok() && values.value().size() == 2) {
        // Nyckelordning: project_name före project_number.
        CHECK(values.value()[0].key == "project_name");
        CHECK(values.value()[0].value == "Luftledning åäö 379–380");
        CHECK(values.value()[0].reference == "Offert åäö");
        CHECK(values.value()[1].key == "project_number");
        CHECK(values.value()[1].value == "007");
        CHECK(values.value()[1].reference == "Uppdrag 1");
    }

    // Tomt värde med kvar referens behåller raden. Tomt värde och tom referens tar bort den.
    CHECK(projectdb::setDocValue(q, {std::string(projectdb::kProjectNumberKey), "", "Uppdrag 1"}).ok());
    auto kept = projectdb::docValues(q);
    CHECK(kept.ok() && kept.value().size() == 2);
    if (kept.ok() && kept.value().size() == 2)
        CHECK(kept.value()[1].value.empty() && kept.value()[1].reference == "Uppdrag 1");
    CHECK(projectdb::setDocValue(q, {std::string(projectdb::kProjectNumberKey), "", ""}).ok());
    CHECK(projectdb::setDocValue(q, {std::string(projectdb::kProjectNameKey), "", ""}).ok());
    auto none = projectdb::docValues(q);
    CHECK(none.ok() && none.value().empty());

    // Linraderna rörs inte av projektnycklarna, och en lina på fel nyckel nekas som förut.
    CHECK(projectdb::setDocValue(q, {std::string(projectdb::kProjectNumberKey), "0012", ""}).ok());
    CHECK(projectdb::setDocValue(q, {std::string(projectdb::kPhaseConductorKey), "Okänd lina", ""}).error().code ==
          ErrorCode::Invalid);
    CHECK(publishNow(q));
    q.close();
    auto again = projectdb::ProjectDb::open(path, options());
    CHECK(again.ok());
    if (!again.ok())
        return;
    auto last = projectdb::docValues(again.value());
    CHECK(last.ok() && last.value().size() == 1);
    if (last.ok() && last.value().size() == 1)
        CHECK(last.value()[0].key == "project_number" && last.value()[0].value == "0012");
}

// Linkopiorna: kopiering, återanvändning med andra versaler, Samma, okänd lina, rensning av
// oanvända linor, uppdatering från registret och ogiltiga linor.
void testConductorCopies()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Linor.kalkyl"), "Linor", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    const conductor::Conductor base = curlew();

    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, base).ok());
    auto list = projectdb::projectConductors(p);
    CHECK(list.ok() && list.value().size() == 1);
    if (list.ok() && list.value().size() == 1) {
        CHECK(list.value()[0].id > 0);
        CHECK(list.value()[0].name == base.name);
        CHECK(conductor::sameConductorData(list.value()[0], base));
        CHECK(list.value()[0].breakingLoadKn && *list.value()[0].breakingLoadKn == 165);
    }
    checkConductorsConsistent(p);

    conductor::Conductor changed = base;
    changed.name = lowerAscii(base.name);
    changed.diameterMm = 32;
    CHECK(projectdb::setDocConductor(p, projectdb::kTopLeftConductorKey, changed).ok());
    list = projectdb::projectConductors(p);
    CHECK(list.ok() && list.value().size() == 1);
    if (list.ok() && list.value().size() == 1) {
        CHECK(list.value()[0].diameterMm == 31.7);
        CHECK(list.value()[0].name == base.name);
    }
    auto docs = projectdb::docValues(p);
    CHECK(docs.ok() && docs.value().size() == 2);
    if (docs.ok())
        for (const projectdb::DocValue& v : docs.value())
            CHECK(v.value == base.name);
    checkConductorsConsistent(p);

    CHECK(projectdb::setDocValue(p, {"top_conductor_right", "Samma", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"phase_conductor", "Okänd lina", ""}).error().code ==
          ErrorCode::Invalid);
    CHECK(projectdb::setDocValue(p, {"phase_conductor", "Samma", ""}).error().code ==
          ErrorCode::Invalid);
    CHECK(projectdb::setDocConductor(p, "temp_max", base).error().code == ErrorCode::Invalid);
    checkConductorsConsistent(p);

    const conductor::Conductor other = otherConductor();
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, other).ok());
    list = projectdb::projectConductors(p);
    CHECK(list.ok() && list.value().size() == 2);
    checkConductorsConsistent(p);
    CHECK(projectdb::setDocConductor(p, projectdb::kTopLeftConductorKey, other).ok());
    list = projectdb::projectConductors(p);
    CHECK(list.ok() && list.value().size() == 1);
    if (list.ok() && list.value().size() == 1)
        CHECK(list.value()[0].name == other.name);
    checkConductorsConsistent(p);

    conductor::Conductor fresh = other;
    fresh.diameterMm = 33;
    fresh.type = "Ny typ";
    std::int64_t oldId = list.ok() && !list.value().empty() ? list.value()[0].id : -1;
    CHECK(projectdb::refreshProjectConductor(p, fresh).ok());
    list = projectdb::projectConductors(p);
    CHECK(list.ok() && list.value().size() == 1);
    if (list.ok() && list.value().size() == 1) {
        CHECK(list.value()[0].diameterMm == 33);
        CHECK(list.value()[0].type == "Ny typ");
        CHECK(list.value()[0].id == oldId);
    }
    conductor::Conductor missing = fresh;
    missing.name = "Finns inte";
    CHECK(projectdb::refreshProjectConductor(p, missing).error().code == ErrorCode::NotFound);

    conductor::Conductor bad = base;
    bad.diameterMm = 0;
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, bad).error().code ==
          ErrorCode::Invalid);
    CHECK(projectdb::refreshProjectConductor(p, bad).error().code == ErrorCode::Invalid);
    checkConductorsConsistent(p);
}

// En beräkning sparas och läses tillbaka med samma värden och ordning, stolpar ersätts vid ny
// sparning, och ingen lina kopieras in i projektet.
void testNormalSpanRoundTrip()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Beräkning.kalkyl"), "Beräkning", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();

    projectdb::NormalSpan ns;
    ns.note = "Anteckning åäö";
    ns.limits = {1.6, 0.4, 2.0, 0.9, 1.2};
    ns.poles = exampleC();
    ns.poles[0].heightM = std::nullopt;
    ns.poles.insert(ns.poles.begin() + 2, ancalc::SpanPole{});
    CHECK(ns.poles.size() == 5);

    auto id = projectdb::saveNormalSpan(p, ns);
    CHECK(id.ok());
    if (!id.ok())
        return;
    CHECK(id.value() > 0);

    auto read = projectdb::normalSpan(p, id.value());
    CHECK(read.ok() && read.value().has_value());
    if (!read.ok() || !read.value())
        return;
    const projectdb::NormalSpan& got = *read.value();
    CHECK(got.id == id.value());
    CHECK(got.note == "Anteckning åäö");
    CHECK(got.limits.longest == 1.6 && got.limits.shortest == 0.4 && got.limits.adjacent == 2.0);
    CHECK(got.limits.localMin == 0.9 && got.limits.localMax == 1.2);
    CHECK(got.docKeys.empty());
    CHECK(!got.createdUtc.empty() && !got.modifiedUtc.empty());
    CHECK(countIn(p, "SELECT count(*) FROM project_conductor") == 0);
    CHECK(got.poles.size() == 4);
    if (got.poles.size() == 4) {
        const std::vector<ancalc::SpanPole> want = exampleC();
        for (std::size_t i = 0; i < 4; ++i) {
            CHECK(got.poles[i].pole == want[i].pole);
            CHECK(got.poles[i].lengthM == want[i].lengthM);
            if (i == 0)
                CHECK(!got.poles[i].heightM.has_value());
            else
                CHECK(got.poles[i].heightM == want[i].heightM);
        }
    }

    auto all = projectdb::normalSpans(p);
    CHECK(all.ok() && all.value().size() == 1);
    checkConductorsConsistent(p);

    projectdb::NormalSpan again = got;
    again.poles.pop_back();
    auto id2 = projectdb::saveNormalSpan(p, again);
    CHECK(id2.ok() && id2.value() == id.value());
    read = projectdb::normalSpan(p, id.value());
    CHECK(read.ok() && read.value() && read.value()->poles.size() == 3);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span_pole") == 3);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span") == 1);

    auto none = projectdb::normalSpan(p, 9999);
    CHECK(none.ok() && !none.value().has_value());
    checkConductorsConsistent(p);
}

// Kopplingar mellan rader i Dokumentation och beräkningar: tömt manuellt värde, flera rader per
// beräkning, en beräkning per rad, bortkoppling, okända nycklar och primärnyckeln.
void testNormalSpanLinking()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Koppling.kalkyl"), "Koppling", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    const std::string before = projectdb::normalSpanDocKey(projectdb::Wire::Phase, projectdb::Stage::Before);
    const std::string after = projectdb::normalSpanDocKey(projectdb::Wire::Phase, projectdb::Stage::After);
    CHECK(before == "ns_calc_phase_before" && after == "ns_calc_phase_after");
    CHECK(projectdb::normalSpanDocKey(projectdb::Wire::TopLeft, projectdb::Stage::After) ==
          "ns_calc_top_left_after");
    CHECK(projectdb::normalSpanDocKey(projectdb::Wire::TopRight, projectdb::Stage::Before) ==
          "ns_calc_top_right_before");

    CHECK(projectdb::setDocValue(p, {before, "343.4", "STO252-532"}).ok());
    projectdb::NormalSpan ns;
    ns.poles = exampleC();
    auto x = projectdb::saveNormalSpan(p, ns, before);
    CHECK(x.ok());
    if (!x.ok())
        return;
    auto docs = projectdb::docValues(p);
    CHECK(docs.ok() && docs.value().size() == 1);
    if (docs.ok() && docs.value().size() == 1) {
        CHECK(docs.value()[0].key == before);
        CHECK(docs.value()[0].value.empty());
        CHECK(docs.value()[0].reference == "STO252-532");
    }

    CHECK(projectdb::linkNormalSpan(p, x.value(), after).ok());
    auto readX = projectdb::normalSpan(p, x.value());
    CHECK(readX.ok() && readX.value() && readX.value()->docKeys.size() == 2);

    auto y = projectdb::saveNormalSpan(p, ns);
    CHECK(y.ok());
    if (!y.ok())
        return;
    CHECK(projectdb::linkNormalSpan(p, y.value(), before).ok());
    auto readY = projectdb::normalSpan(p, y.value());
    CHECK(readY.ok() && readY.value() && readY.value()->docKeys == std::vector<std::string>{before});
    readX = projectdb::normalSpan(p, x.value());
    CHECK(readX.ok() && readX.value() && readX.value()->docKeys == std::vector<std::string>{after});

    CHECK(projectdb::unlinkDocRow(p, after).ok());
    readX = projectdb::normalSpan(p, x.value());
    CHECK(readX.ok() && readX.value() && readX.value()->docKeys.empty());

    CHECK(projectdb::linkNormalSpan(p, y.value(), "temp_max").error().code == ErrorCode::Invalid);
    CHECK(projectdb::linkNormalSpan(p, y.value(), "x").error().code == ErrorCode::Invalid);
    CHECK(projectdb::saveNormalSpan(p, ns, "x").error().code == ErrorCode::Invalid);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span") == 2);

    auto direct = p.local().exec("INSERT INTO doc_normal_span(doc_key, span_id) VALUES('" + before +
                                 "', " + std::to_string(x.value()) + ")");
    CHECK(!direct.ok());
}

// Ta bort en beräkning: stolpar och kopplingar försvinner, saknat id är inget fel, och
// Dokumentationens linor rörs inte.
void testNormalSpanRemove()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Ta bort.kalkyl"), "Ta bort", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    projectdb::NormalSpan ns;
    ns.poles = exampleC();
    auto id = projectdb::saveNormalSpan(p, ns, "ns_calc_phase_before");
    CHECK(id.ok());
    if (!id.ok())
        return;
    CHECK(projectdb::linkNormalSpan(p, id.value(), "ns_calc_phase_after").ok());
    CHECK(countIn(p, "SELECT count(*) FROM doc_normal_span") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span_pole") == 4);

    CHECK(projectdb::removeNormalSpan(p, id.value()).ok());
    CHECK(countIn(p, "SELECT count(*) FROM normal_span") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM doc_normal_span") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span_pole") == 0);
    CHECK(projectdb::removeNormalSpan(p, 9999).ok());

    // Faslinans lina blir kvar när en beräkning sparas och tas bort.
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, curlew()).ok());
    auto id2 = projectdb::saveNormalSpan(p, ns);
    CHECK(id2.ok());
    if (id2.ok())
        CHECK(projectdb::removeNormalSpan(p, id2.value()).ok());
    CHECK(countIn(p, "SELECT count(*) FROM project_conductor") == 1);
    checkConductorsConsistent(p);
}

// ---- Linberäkningarna ----

// Sant när två tal skiljer sig med högst tol relativt b.
bool relClose(double a, double b, double tol)
{
    return std::fabs(a - b) <= tol * std::fabs(b);
}

// Dotterel, linan i T1 (fas 1, bilaga A).
conductor::Conductor dotterel()
{
    conductor::Conductor c;
    c.name = "124 mm² OPGW AFL 1x48 SMF 14230/20-01 (Dotterel)";
    c.areaMm2 = 124;
    c.diameterMm = 14.9;
    c.eInitialMpa = 89000;
    c.ePermanentMpa = 95000;
    c.eInitialLimitMpa = 180;
    c.eivConstant = 40;
    c.alphaE6PerC = 17.1;
    c.creepTempC = 23.391812865497073;
    c.weightNPerM = 5.34;
    c.breakingLoadKn = 77.7;
    return c;
}

// T1: Dotterel, aₙ 314,6 m, σ₀ 90 MPa, T0 0, min -50 och max +50 med standardmallen.
linecalc::LineInput t1Input(linecalc::CalcMode mode)
{
    linecalc::LineInput in = linecalc::newLineInput(mode);
    in.conductor = dotterel();
    in.normalSpanM = 314.6;
    in.tensionMpa = 90;
    return in;
}

// Ett T1 där varje fält i LineInput, LineConstants och LoadCase har ett värde som skiljer sig
// från förvalet: alla temperaturkällor och vindtryckskällor, L satt och tomt, och manuell last.
linecalc::LineInput variedInput()
{
    using linecalc::PressureSource;
    using linecalc::TempSource;
    linecalc::LineInput in = t1Input(linecalc::CalcMode::Excel);
    in.conductor->type = "Typ åäö";
    in.refTempC = 5;
    in.minTempC = -45;
    in.maxTempC = 65;
    in.shortCircuitTempC = 120;
    in.lineHeightM = 30;
    in.normalWindNPerM2 = 550;
    in.highWindNPerM2 = 850;
    in.constants.iceDensityKgM3 = 900.5;
    in.constants.pi = 3.14159;
    in.constants.gravity = 9.80665;
    in.constants.gustFactor = 1.1;
    in.constants.resonanceFactor = 0.6;
    in.constants.dragFactor = 1.2;
    in.constants.minIceNPerM = 25;
    in.constants.maxUtilizationPercent = 60;
    in.constants.transpositionCase = 3;
    const TempSource temps[] = {TempSource::Fixed, TempSource::Min, TempSource::MinPlus20,
                                TempSource::Max, TempSource::ShortCircuit,
                                TempSource::ShortCircuitRise};
    const PressureSource pressures[] = {PressureSource::Fixed, PressureSource::Normal,
                                        PressureSource::High};
    for (std::size_t i = 0; i < in.cases.size(); ++i) {
        linecalc::LoadCase& c = in.cases[i];
        const double n = static_cast<double>(i);
        c.tempSource = temps[i % 6];
        c.tempC = n + 0.25;
        c.name = "Last  åäö " + std::to_string(i);
        c.standardCase = i % 2 == 0 ? "1a" : "2a";
        c.clearanceCase = "H" + std::to_string(i);
        if (i % 2 == 1)
            c.windFromCase = static_cast<int>(i) + 1;
        else
            c.windFromCase.reset();
        c.windMagnitudePercent = 10 + n;
        c.pressureSource = pressures[i % 3];
        c.charPressureNPerM2 = 100 + n;
        c.refHeightM = 7 + n;
        c.pressureGradientNPerM3 = 0.5 + n;
        c.iceThicknessMm = 3 + n * 0.5;
        c.manual.reset();
    }
    in.cases[3].manual = linecalc::ManualLoad{16.5, 12.25};
    return in;
}

// Kontrollerar att två indata är lika i varje fält.
void checkSameInput(const linecalc::LineInput& a, const linecalc::LineInput& b)
{
    CHECK(a.mode == b.mode);
    CHECK(a.conductor.has_value() == b.conductor.has_value());
    if (a.conductor && b.conductor)
        CHECK(conductor::sameConductorValues(*a.conductor, *b.conductor));
    CHECK(a.normalSpanM == b.normalSpanM);
    CHECK(a.tensionMpa == b.tensionMpa);
    CHECK(a.refTempC == b.refTempC);
    CHECK(a.minTempC == b.minTempC);
    CHECK(a.maxTempC == b.maxTempC);
    CHECK(a.shortCircuitTempC == b.shortCircuitTempC);
    CHECK(a.lineHeightM == b.lineHeightM);
    CHECK(a.normalWindNPerM2 == b.normalWindNPerM2);
    CHECK(a.highWindNPerM2 == b.highWindNPerM2);
    CHECK(a.constants.iceDensityKgM3 == b.constants.iceDensityKgM3);
    CHECK(a.constants.pi == b.constants.pi);
    CHECK(a.constants.gravity == b.constants.gravity);
    CHECK(a.constants.gustFactor == b.constants.gustFactor);
    CHECK(a.constants.resonanceFactor == b.constants.resonanceFactor);
    CHECK(a.constants.dragFactor == b.constants.dragFactor);
    CHECK(a.constants.minIceNPerM == b.constants.minIceNPerM);
    CHECK(a.constants.maxUtilizationPercent == b.constants.maxUtilizationPercent);
    CHECK(a.constants.transpositionCase == b.constants.transpositionCase);
    for (std::size_t i = 0; i < a.cases.size(); ++i) {
        const linecalc::LoadCase& x = a.cases[i];
        const linecalc::LoadCase& y = b.cases[i];
        CHECK(x.tempSource == y.tempSource);
        CHECK(x.tempC == y.tempC);
        CHECK(x.name == y.name);
        CHECK(x.standardCase == y.standardCase);
        CHECK(x.clearanceCase == y.clearanceCase);
        CHECK(x.windFromCase == y.windFromCase);
        CHECK(x.windMagnitudePercent == y.windMagnitudePercent);
        CHECK(x.pressureSource == y.pressureSource);
        CHECK(x.charPressureNPerM2 == y.charPressureNPerM2);
        CHECK(x.refHeightM == y.refHeightM);
        CHECK(x.pressureGradientNPerM3 == y.pressureGradientNPerM3);
        CHECK(x.iceThicknessMm == y.iceThicknessMm);
        CHECK(x.manual.has_value() == y.manual.has_value());
        if (x.manual && y.manual) {
            CHECK(x.manual->iceNPerM == y.manual->iceNPerM);
            CHECK(x.manual->windNPerM == y.manual->windNPerM);
        }
    }
}

// Läser linberäkningen id och svarar med den, eller en tom beräkning när den saknas.
projectdb::LineCalc readCalc(projectdb::ProjectDb& p, std::int64_t id)
{
    auto calc = projectdb::lineCalc(p, id);
    CHECK(calc.ok());
    CHECK(calc.ok() && calc.value().has_value());
    if (calc.ok() && calc.value())
        return *calc.value();
    return {};
}

// En manuell linberäkning av ett T1.
projectdb::LineCalc manualCalc(const linecalc::LineInput& input)
{
    projectdb::LineCalc lc;
    lc.input = input;
    return lc;
}

// En kopplad linberäkning på raden docSource. Indata har ingen lina, aₙ eller σ₀.
projectdb::LineCalc linkedCalc(const std::string& docSource)
{
    projectdb::LineCalc lc;
    lc.docSource = docSource;
    lc.input = linecalc::newLineInput(linecalc::CalcMode::New);
    return lc;
}

// Källor till upplösningen byggda för hand, med Dotterel som enda lina i projektet.
projectdb::DocLineSources makeDocs(std::initializer_list<projectdb::DocValue> values)
{
    projectdb::DocLineSources s;
    s.values = values;
    s.conductors = {dotterel()};
    return s;
}

// Upplysningen för ett fält, eller null.
const linecalc::LineIssue* issueFor(const std::vector<linecalc::LineIssue>& issues,
                                    linecalc::LineField field)
{
    for (const linecalc::LineIssue& issue : issues)
        if (issue.field == field)
            return &issue;
    return nullptr;
}

// Sant när upplösningens källor har fältet med nyckeln.
bool hasSource(const projectdb::ResolvedLineInput& r, projectdb::LineSourceField field,
               const std::string& key)
{
    for (const auto& s : r.sources)
        if (s.field == field && s.docKey == key)
            return true;
    return false;
}

// Skapar ett projekt för ett test och svarar med det, eller ett fel som gör att testet hoppas över.
bool openTestProject(const char* name, std::optional<projectdb::ProjectDb>& out)
{
    auto created = projectdb::ProjectDb::create(join(g_share, std::string(name) + ".kalkyl"), name, options());
    CHECK(created.ok());
    if (!created.ok())
        return false;
    out.emplace(std::move(created.value()));
    return true;
}

// Skapar projektfilen som v0.2.0 hade den: steg 1 och 2, user_version 2 och uppgifter i alla
// tabeller från steg 2. Namnet är åäö-v020, och normalspannet har egna gränser.
bool writeV020Project(const std::string& path)
{
    db::OpenOptions o;
    o.mode = db::OpenMode::CreateNew;
    auto d = db::Database::open(path, o);
    CHECK(d.ok());
    if (!d.ok())
        return false;
    const std::string head =
        "PRAGMA application_id = " + std::to_string(projectdb::kApplicationId) +
        "; PRAGMA user_version = 2; "
        "CREATE TABLE project (id INTEGER PRIMARY KEY CHECK (id = 1), name TEXT NOT NULL, "
        "created_utc TEXT NOT NULL, created_with TEXT NOT NULL); ";
    bool ok = d.value().exec(head).ok();
    ok = ok && d.value().exec(std::string(projectdb::dev::kStep2)).ok();
    const std::string data = R"sql(
INSERT INTO project VALUES (1, 'åäö-v020', '2026-11-24T12:00:00Z', 'Kalkyl 0.2.0');
INSERT INTO project_conductor(name, type, area_mm2, diameter_mm, e_initial_mpa, e_permanent_mpa,
                              e_initial_limit_mpa, eiv_constant, alpha_e6_per_c,
                              creep_strain_permille, creep_temp_c, weight_n_per_m,
                              breaking_load_kn, copied_utc)
VALUES ('593 mm² FeAl CURLEW', 'FeAl CURLEW', 593, 31.7, 52000, 72000, 120, 90, 19, 0.4, 21,
        19.6, 165, '2026-11-24T12:00:00Z');
INSERT INTO doc_value(key, value, reference) VALUES
    ('phase_conductor', '593 mm² FeAl CURLEW', ''),
    ('tension_phase', '90', 'Ref åäö'),
    ('temp_max', '50', ''),
    ('line_calc_phase_before', '354', 'Excel');
INSERT INTO normal_span(id, note, limit_longest, limit_shortest, limit_adjacent, limit_local_min,
                        limit_local_max, created_utc, modified_utc)
VALUES (1, 'Exempel C åäö', 1.6, 0.4, 2.2, 0.9, 1.2, '2026-11-24T12:00:00Z', '2026-11-24T12:00:00Z');
INSERT INTO normal_span_pole(span_id, position, pole, length_m, height_m) VALUES
    (1, 0, 'P0', 250, 10), (1, 1, 'P1', 300, 20), (1, 2, 'P2', 200, 15), (1, 3, 'P3', 400, 30);
INSERT INTO doc_normal_span(doc_key, span_id) VALUES ('ns_calc_phase_before', 1);
)sql";
    ok = ok && d.value().exec(data).ok();
    CHECK(ok);
    return ok;
}

// Kontrollerar att allt som v0.2.0-filen innehöll finns kvar i det öppnade projektet.
void checkV020Data(projectdb::ProjectDb& p)
{
    CHECK(p.info().name == "åäö-v020");
    CHECK(p.info().createdWith == "Kalkyl 0.2.0");
    auto conductors = projectdb::projectConductors(p);
    CHECK(conductors.ok() && conductors.value().size() == 1);
    if (conductors.ok() && conductors.value().size() == 1) {
        conductor::Conductor expected = curlew();
        CHECK(conductor::sameConductorValues(conductors.value()[0], expected));
    }
    auto values = projectdb::docValues(p);
    CHECK(values.ok() && values.value().size() == 4);
    if (values.ok()) {
        for (const auto& v : values.value()) {
            if (v.key == "phase_conductor")
                CHECK(v.value == curlew().name);
            else if (v.key == "tension_phase")
                CHECK(v.value == "90" && v.reference == "Ref åäö");
            else if (v.key == "temp_max")
                CHECK(v.value == "50");
            else if (v.key == "line_calc_phase_before")
                CHECK(v.value == "354" && v.reference == "Excel");
            else
                CHECK(false);
        }
    }
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && spans.value().size() == 1);
    if (spans.ok() && spans.value().size() == 1) {
        const projectdb::NormalSpan& ns = spans.value()[0];
        CHECK(ns.note == "Exempel C åäö");
        CHECK(ns.poles.size() == 4);
        CHECK(ns.limits.longest == 1.6 && ns.limits.shortest == 0.4 && ns.limits.adjacent == 2.2);
        CHECK(ns.limits.localMin == 0.9 && ns.limits.localMax == 1.2);
        CHECK(ns.docKeys.size() == 1 && ns.docKeys[0] == "ns_calc_phase_before");
    }
}

// Ett projekt som v0.2.0 hade det migreras till det senaste steget: allt gammalt finns kvar, de
// nya delarna fungerar, och originalet har det nya user_version efter publicering och ny öppning.
void testMigrateFromV020()
{
    const std::string path = join(g_share, "Från 0.2.0.kalkyl");
    if (!writeV020Project(path))
        return;
    std::int64_t savedId = 0;
    {
        auto opened = projectdb::ProjectDb::open(path, options());
        CHECK(opened.ok());
        if (!opened.ok()) {
            std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
            return;
        }
        projectdb::ProjectDb& p = opened.value();
        CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
        CHECK(countIn(p, kSchemaTablesSql) == 25);
        checkV020Data(p);

        auto none = projectdb::lineCalcs(p);
        CHECK(none.ok() && none.value().empty());
        auto id = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::Excel)),
                                          "line_calc_phase_after");
        CHECK(id.ok());
        if (id.ok()) {
            savedId = id.value();
            const projectdb::LineCalc back = readCalc(p, savedId);
            checkSameInput(back.input, t1Input(linecalc::CalcMode::Excel));
            CHECK(back.docKeys.size() == 1 && back.docKeys[0] == "line_calc_phase_after");
        }
        CHECK(publishNow(p));
        p.close();
    }
    CHECK(scalar(path, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(scalar(path, "SELECT count(*) FROM project WHERE name = 'åäö-v020'") == 1);
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    checkV020Data(reopened.value());
    const projectdb::LineCalc back = readCalc(reopened.value(), savedId);
    checkSameInput(back.input, t1Input(linecalc::CalcMode::Excel));
    CHECK(back.docKeys.size() == 1 && back.docKeys[0] == "line_calc_phase_after");
}

// ---- Stolptabell före ----

// En rad i stolptabellen med de åtta fälten i tabellens ordning.
poletable::PoleRow poleRow(const char* pole, const char* av, const char* ah, const char* span,
                           const char* north, const char* east, const char* height, const char* lkl)
{
    poletable::PoleRow row;
    row.pole = pole;
    row.av = av;
    row.ah = ah;
    row.spanM = span;
    row.north = north;
    row.east = east;
    row.height = height;
    row.lkl = lkl;
    return row;
}

// Tre stolpar med tio decimaler i Koordinat N, 44.10 med avslutande nolla, negativt tal, noll,
// tomma tal och text med åäö. Raderna har ingen tom rad.
std::vector<poletable::PoleRow> tenDecimalRows()
{
    return {poleRow("ST0378", "363", "362", "348", "6512240.8500000000", "412181.98", "44.19", "255/262"),
            poleRow("Åkerö-ÄÖ", "", "-12.5", "0", "", "", "", ""),
            poleRow("ST0381", "44.10", "", "", "6511247.0800000000", "411804.35", "30.01", "262/262")};
}

// Raderna med id 1, 2, 3 ... i tabellens ordning: det Stolptabell efter ger tillbaka när alla rader
// saknade id vid sparningen.
std::vector<poletable::PoleRow> withIds(std::vector<poletable::PoleRow> rows)
{
    for (std::size_t i = 0; i < rows.size(); ++i)
        rows[i].id = static_cast<std::int64_t>(i) + 1;
    return rows;
}

// Raderna med id 0, för jämförelser av fälten.
std::vector<poletable::PoleRow> withoutIds(std::vector<poletable::PoleRow> rows)
{
    for (poletable::PoleRow& row : rows)
        row.id = 0;
    return rows;
}

// Sparar och läser tillbaka Stolptabell före: en ny tabell är tom, alla fält kommer tillbaka
// exakt, tomma rader mitt i finns kvar och tomma rader sist är borta, talen lagras som text,
// tomma tal som NULL, och en ny sparning ersätter allt.
void testPoleTableRoundTrip()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Stolptabell", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    auto none = projectdb::polesBefore(p);
    CHECK(none.ok() && none.value().empty());

    std::vector<poletable::PoleRow> rows = tenDecimalRows();
    rows.insert(rows.begin() + 2, poletable::PoleRow{});   // tom rad mitt i
    rows.push_back({});                                    // två tomma rader sist
    rows.push_back({});
    CHECK(projectdb::setPolesBefore(p, rows).ok());

    auto back = projectdb::polesBefore(p);
    CHECK(back.ok());
    if (back.ok()) {
        const std::vector<poletable::PoleRow> expected = {rows[0], rows[1], rows[2], rows[3]};
        CHECK(back.value().size() == 4);
        CHECK(back.value() == expected);
        if (back.value().size() == 4) {
            CHECK(poletable::isEmptyRow(back.value()[2]));
            CHECK(back.value()[0].north == "6512240.8500000000");
            CHECK(back.value()[1].pole == "Åkerö-ÄÖ" && back.value()[1].ah == "-12.5");
            CHECK(back.value()[1].spanM == "0");
            CHECK(back.value()[3].av == "44.10");
        }
    }
    CHECK(countIn(p, "SELECT count(*) FROM pole_before") == 4);
    CHECK(countIn(p, "SELECT max(position) FROM pole_before") == 3);
    CHECK(countIn(p, "SELECT count(*) FROM pole_before WHERE position = 0 AND "
                     "coord_n = '6512240.8500000000' AND typeof(coord_n) = 'text'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pole_before WHERE position = 1 AND "
                     "typeof(span_m) = 'text' AND span_m = '0' AND typeof(coord_n) = 'null'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pole_before WHERE position = 3 AND av = '44.10' AND "
                     "typeof(av) = 'text' AND typeof(ah) = 'null'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pole_before WHERE position = 2 AND pole = '' AND lkl = '' AND "
                     "av IS NULL AND ah IS NULL AND span_m IS NULL AND coord_n IS NULL AND "
                     "coord_e IS NULL AND coord_h IS NULL") == 1);

    // Publicering, stängning och ny öppning bevarar tabellen.
    CHECK(publishNow(p));
    const std::string path = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (reopened.ok()) {
        auto again = projectdb::polesBefore(reopened.value());
        CHECK(again.ok() && again.value().size() == 4);
        if (again.ok() && back.ok())
            CHECK(again.value() == back.value());

        // En ny sparning ersätter allt, och en tom lista tömmer tabellen.
        CHECK(projectdb::setPolesBefore(reopened.value(), {poleRow("ny", "1", "", "", "", "", "", "")}).ok());
        auto replaced = projectdb::polesBefore(reopened.value());
        CHECK(replaced.ok() && replaced.value().size() == 1 && replaced.value()[0].pole == "ny");
        CHECK(countIn(reopened.value(), "SELECT count(*) FROM pole_before") == 1);
        CHECK(projectdb::setPolesBefore(reopened.value(), {}).ok());
        CHECK(countIn(reopened.value(), "SELECT count(*) FROM pole_before") == 0);
        // Bara tomma rader sparas inte heller.
        CHECK(projectdb::setPolesBefore(reopened.value(), {poletable::PoleRow{}, poletable::PoleRow{}}).ok());
        CHECK(countIn(reopened.value(), "SELECT count(*) FROM pole_before") == 0);
    }
}

// ---- Automatiskt läge ----

using projectdb::Stage;
using projectdb::Wire;

// Bilaga A i planen: tio stolpar ST0100 till ST0109 med spannlängder, H och LKL.
std::vector<poletable::PoleRow> annexRows()
{
    return {poleRow("ST0100", "300", "300", "", "6512000.00", "412000.00", "40.0", "255/262"),
            poleRow("ST0101", "310", "310", "300", "6511700.00", "411950.00", "42.5", ""),
            poleRow("ST0102", "300", "300", "320", "6511380.00", "411900.00", "45.0", "262/262"),
            poleRow("ST0103", "315", "315", "280", "6511100.00", "411860.00", "43.0", ""),
            poleRow("ST0104", "330", "330", "350", "6510750.00", "411810.00", "47.5", "262/262"),
            poleRow("ST0105", "300", "300", "310", "6510440.00", "411770.00", "50.0", ""),
            poleRow("ST0106", "310", "310", "290", "6510150.00", "411730.00", "48.0", "241/241"),
            poleRow("ST0107", "315", "315", "330", "6509820.00", "411690.00", "46.5", ""),
            poleRow("ST0108", "285", "285", "300", "6509520.00", "411650.00", "44.0", ""),
            poleRow("ST0109", "270", "270", "270", "6509250.00", "411610.00", "41.0", "255/262")};
}

// Läget på med faslinan ST0102–ST0107 och topplinorna ST0101–ST0108.
projectdb::AutoSettings standardSettings()
{
    projectdb::AutoSettings s;
    s.enabled = true;
    s.ranges[0] = {"ST0102", "ST0107"};
    s.ranges[1] = {"ST0101", "ST0108"};
    return s;
}

// Lagringstexten för skedet och linan i auto_calc.
const char* stageName(Stage stage)
{
    return stage == Stage::Before ? "before" : "after";
}
const char* wireName(Wire wire)
{
    return wire == Wire::Phase ? "phase" : wire == Wire::TopLeft ? "top_left" : "top_right";
}

// Id:na som auto_calc har reserverat för skedet och linan.
struct Reserved {
    bool exists = false;
    std::int64_t spanId = 0;
    std::int64_t calcId = 0;
};
Reserved reservedIds(projectdb::ProjectDb& p, Stage stage, Wire wire)
{
    const std::string from = std::string(" FROM auto_calc WHERE stage = '") + stageName(stage) +
                             "' AND wire = '" + wireName(wire) + "'";
    Reserved r;
    r.exists = countIn(p, "SELECT count(*)" + from) == 1;
    if (r.exists) {
        r.spanId = countIn(p, "SELECT span_id" + from);
        r.calcId = countIn(p, "SELECT calc_id" + from);
    }
    return r;
}

// Sant när topplina höger är Samma (ingen rad, tom eller Samma).
bool topIsSame(projectdb::ProjectDb& p)
{
    auto values = projectdb::docValues(p);
    CHECK(values.ok());
    if (values.ok())
        for (const auto& v : values.value())
            if (v.key == projectdb::kTopRightConductorKey)
                return v.value.empty() || v.value == projectdb::kSameConductor;
    return true;
}

// Anteckningen på en automatisk beräkning enligt planen 7.7.
std::string expectedNote(Stage stage, Wire wire, bool same, const automode::PoleRange& range)
{
    const std::string word = wire == Wire::Phase     ? "faslinan"
                             : wire == Wire::TopLeft ? (same ? "topplinorna" : "topplina vänster")
                                                     : "topplina höger";
    const std::string table = stage == Stage::Before ? "Stolptabell före" : "Stolptabell efter";
    const std::string note = "Automatisk · " + table + " · " + word;
    if (range.fromPole.empty() || range.toPole.empty())
        return note + ", sträckan är inte vald";
    return note + " " + range.fromPole + "–" + range.toPole;
}

// Jämför de lagrade automatiska beräkningarna med det som stolptabellerna, sträckorna och
// Samma ger: stolpar, sträckans läsning och anteckningen för varje aktiv lina, och att inaktiva
// linor inte har några rader i normal_span och line_calc.
void checkAutoMatches(projectdb::ProjectDb& p)
{
    const bool same = topIsSame(p);
    for (Stage stage : {Stage::Before, Stage::After}) {
        auto settings = projectdb::autoSettings(p, stage);
        auto rows = projectdb::poles(p, stage);
        CHECK(settings.ok() && rows.ok());
        if (!settings.ok() || !rows.ok())
            return;
        for (Wire wire : {Wire::Phase, Wire::TopLeft, Wire::TopRight}) {
            const std::size_t index = wire == Wire::Phase ? 0 : wire == Wire::TopLeft ? 1 : 2;
            const bool active = settings.value().enabled && (wire != Wire::TopRight || !same);
            const Reserved r = reservedIds(p, stage, wire);
            if (!active) {
                if (r.exists) {
                    CHECK(countIn(p, "SELECT count(*) FROM normal_span WHERE id = " + std::to_string(r.spanId)) == 0);
                    CHECK(countIn(p, "SELECT count(*) FROM line_calc WHERE id = " + std::to_string(r.calcId)) == 0);
                }
                continue;
            }
            CHECK(r.exists);
            if (!r.exists)
                continue;
            const automode::PoleRange range = settings.value().ranges[index];
            const automode::RangeSpan span = automode::rangeSpan(
                rows.value(), range, projectdb::autoLineWord(wire, same), projectdb::poleTableName(stage));
            std::vector<ancalc::SpanPole> expected;
            for (const ancalc::SpanPole& pole : span.poles)
                if (!pole.pole.empty() || pole.lengthM || pole.heightM)
                    expected.push_back(pole);

            auto ns = projectdb::normalSpan(p, r.spanId);
            CHECK(ns.ok() && ns.value().has_value());
            if (ns.ok() && ns.value()) {
                const projectdb::NormalSpan& n = *ns.value();
                CHECK(n.automatic.has_value());
                CHECK(n.poles.size() == expected.size());
                for (std::size_t i = 0; i < n.poles.size() && i < expected.size(); ++i) {
                    CHECK(n.poles[i].pole == expected[i].pole);
                    CHECK(n.poles[i].lengthM == expected[i].lengthM);
                    CHECK(n.poles[i].heightM == expected[i].heightM);
                }
                if (n.automatic) {
                    CHECK(n.automatic->stage == stage && n.automatic->wire == wire);
                    CHECK(n.automatic->range == range);
                    CHECK(n.automatic->issue == span.rows.issue);
                    CHECK(n.automatic->firstRow == span.rows.first);
                    CHECK(n.automatic->lastRow == span.rows.last);
                }
                CHECK(n.note == expectedNote(stage, wire, same, range));
                CHECK(n.docKeys.size() == 1 && n.docKeys[0] == projectdb::normalSpanDocKey(wire, stage));
            }
            auto lc = projectdb::lineCalc(p, r.calcId);
            CHECK(lc.ok() && lc.value().has_value());
            if (lc.ok() && lc.value()) {
                CHECK(lc.value()->automatic.has_value());
                CHECK(lc.value()->note == expectedNote(stage, wire, same, range));
                CHECK(lc.value()->docSource == projectdb::lineCalcDocKey(wire, stage));
            }
        }
    }
}

// Sant när den första automatiska normalspannsberäkningen i listan hör till skedet och linan.
const projectdb::NormalSpan* findAutoSpan(const std::vector<projectdb::NormalSpan>& spans, Stage stage,
                                          Wire wire)
{
    for (const projectdb::NormalSpan& ns : spans)
        if (ns.automatic && ns.automatic->stage == stage && ns.automatic->wire == wire)
            return &ns;
    return nullptr;
}

// Antal automatiska beräkningar i listan.
int autoCount(const std::vector<projectdb::NormalSpan>& spans)
{
    int n = 0;
    for (const projectdb::NormalSpan& ns : spans)
        if (ns.automatic)
            ++n;
    return n;
}

// Sant när två tal är lika inom en tusendel.
bool closeTo(double a, double b)
{
    return std::fabs(a - b) < 1e-3;
}

// Stolptabell efter har egen lagring: en ny tabell är tom, alla fält kommer tillbaka exakt som
// för före, och de två tabellerna påverkar inte varandra.
void testPolesAfterRoundTrip()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Stolptabell efter", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    auto none = projectdb::poles(p, Stage::After);
    CHECK(none.ok() && none.value().empty());

    std::vector<poletable::PoleRow> rows = tenDecimalRows();
    rows.insert(rows.begin() + 1, poletable::PoleRow{});   // tom rad mitt i
    rows.push_back({});                                    // tom rad sist
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    auto back = projectdb::poles(p, Stage::After);
    CHECK(back.ok());
    if (back.ok()) {
        const std::vector<poletable::PoleRow> expected = withIds({rows[0], rows[1], rows[2], rows[3]});
        CHECK(back.value() == expected);
        CHECK(withoutIds(back.value()) == std::vector<poletable::PoleRow>({rows[0], rows[1], rows[2], rows[3]}));
    }
    CHECK(countIn(p, "SELECT count(*) FROM pole_after") == 4);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE position = 0 AND "
                     "coord_n = '6512240.8500000000' AND typeof(coord_n) = 'text'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE position = 1 AND pole = '' AND av IS NULL") == 1);
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value().empty());
    CHECK(countIn(p, "SELECT count(*) FROM pole_before") == 0);

    // Före ändras utan att efter rörs.
    CHECK(projectdb::setPolesBefore(p, {poleRow("ny", "1", "", "", "", "", "", "")}).ok());
    auto still = projectdb::poles(p, Stage::After);
    CHECK(still.ok() && back.ok() && still.value() == back.value());
    CHECK(projectdb::poles(p, Stage::Before).ok() && projectdb::poles(p, Stage::Before).value().size() == 1);

    CHECK(publishNow(p));
    const std::string path = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (reopened.ok()) {
        auto again = projectdb::poles(reopened.value(), Stage::After);
        CHECK(again.ok() && back.ok() && again.value() == back.value());
        CHECK(projectdb::setPoles(reopened.value(), Stage::After, {}).ok());
        CHECK(countIn(reopened.value(), "SELECT count(*) FROM pole_after") == 0);
        CHECK(countIn(reopened.value(), "SELECT count(*) FROM pole_before") == 1);
    }
}

// Inställningen för automatiskt läge: förvalet, trimning av Stolpnr, åäö, och att skedena är
// oberoende. Utan stolptabell ger ett läge på inga stolpar men en rad per aktiv lina.
void testAutoSettingsRoundTrip()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Inställning", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    for (Stage stage : {Stage::Before, Stage::After}) {
        auto def = projectdb::autoSettings(p, stage);
        CHECK(def.ok() && def.value() == projectdb::AutoSettings{});
        CHECK(def.ok() && !def.value().enabled && def.value().ranges[0].fromPole.empty());
    }
    CHECK(countIn(p, "SELECT count(*) FROM auto_mode") == 0);

    projectdb::AutoSettings s;
    s.enabled = true;
    s.ranges[0] = {"  ST0102 ", "ST0107" + std::string(1, char{9})};
    s.ranges[1] = {"Åkerö-ÄÖ", " ST0108"};
    s.ranges[2] = {"ST0001", "ST0002"};
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());
    auto back = projectdb::autoSettings(p, Stage::Before);
    CHECK(back.ok());
    if (back.ok()) {
        CHECK(back.value().enabled);
        CHECK(back.value().ranges[0].fromPole == "ST0102" && back.value().ranges[0].toPole == "ST0107");
        CHECK(back.value().ranges[1].fromPole == "Åkerö-ÄÖ" && back.value().ranges[1].toPole == "ST0108");
        CHECK(back.value().ranges[2].fromPole == "ST0001" && back.value().ranges[2].toPole == "ST0002");
    }
    auto after = projectdb::autoSettings(p, Stage::After);
    CHECK(after.ok() && after.value() == projectdb::AutoSettings{});

    projectdb::AutoSettings off;
    off.ranges[0] = {"A", "B"};
    CHECK(projectdb::setAutoSettings(p, Stage::After, off).ok());
    auto afterBack = projectdb::autoSettings(p, Stage::After);
    CHECK(afterBack.ok() && afterBack.value() == off && !afterBack.value().enabled);
    auto beforeAgain = projectdb::autoSettings(p, Stage::Before);
    CHECK(beforeAgain.ok() && back.ok() && beforeAgain.value() == back.value());
    CHECK(countIn(p, "SELECT count(*) FROM auto_mode") == 2);

    // Läget av ger inga automatiska beräkningar, läget på två rader (Samma) utan stolptabell.
    CHECK(countIn(p, "SELECT count(*) FROM normal_span") == 2);
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && autoCount(spans.value()) == 2);
    if (spans.ok()) {
        CHECK(findAutoSpan(spans.value(), Stage::Before, Wire::Phase) != nullptr);
        const projectdb::NormalSpan* top = findAutoSpan(spans.value(), Stage::Before, Wire::TopLeft);
        CHECK(top != nullptr && top->poles.empty());
        if (top && top->automatic)
            CHECK(top->automatic->issue == "Stolpnr Åkerö-ÄÖ finns inte i Stolptabell före.");
    }
    checkAutoMatches(p);
}

// Stolptabell efter blir en kopia av före: rader, sträckor och läge ersätts, före är orört, och de
// automatiska beräkningarna i efter skapas med stabila id.
void testCopyBeforeToAfter()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Kopiera före", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    CHECK(projectdb::setPoles(p, Stage::Before, annexRows()).ok());
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
    // Efter har andra rader och en egen sträcka med läget på.
    CHECK(projectdb::setPoles(p, Stage::After, tenDecimalRows()).ok());
    projectdb::AutoSettings other;
    other.enabled = true;
    other.ranges[0] = {"ST0378", "ST0381"};
    CHECK(projectdb::setAutoSettings(p, Stage::After, other).ok());
    const Reserved oldPhase = reservedIds(p, Stage::After, Wire::Phase);
    CHECK(oldPhase.exists);
    checkAutoMatches(p);

    CHECK(projectdb::copyBeforeToAfter(p).ok());
    auto after = projectdb::poles(p, Stage::After);
    std::vector<poletable::PoleRow> copied = annexRows();   // Av i alla tre faserna
    for (poletable::PoleRow& row : copied) {
        row.av2 = row.av;
        row.av3 = row.av;
    }
    CHECK(after.ok() && after.value() == withIds(copied));
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value() == annexRows());
    auto afterSettings = projectdb::autoSettings(p, Stage::After);
    CHECK(afterSettings.ok() && afterSettings.value() == standardSettings());
    auto beforeSettings = projectdb::autoSettings(p, Stage::Before);
    CHECK(beforeSettings.ok() && beforeSettings.value() == standardSettings());
    CHECK(countIn(p, "SELECT count(*) FROM pole_after") == 10);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE pole = 'Åkerö-ÄÖ'") == 0);

    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && autoCount(spans.value()) == 4);
    if (spans.ok()) {
        const projectdb::NormalSpan* phase = findAutoSpan(spans.value(), Stage::After, Wire::Phase);
        CHECK(phase != nullptr && phase->id == oldPhase.spanId);
        CHECK(phase != nullptr && phase->poles.size() == 6);
        if (phase)
            CHECK(phase->note == "Automatisk · Stolptabell efter · faslinan ST0102–ST0107");
    }
    checkAutoMatches(p);

    // Läget av i före följer med: efter blir av och beräkningarna tas bort, id:na är reserverade.
    projectdb::AutoSettings off = standardSettings();
    off.enabled = false;
    CHECK(projectdb::setAutoSettings(p, Stage::Before, off).ok());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    auto offAfter = projectdb::autoSettings(p, Stage::After);
    CHECK(offAfter.ok() && offAfter.value() == off);
    auto none = projectdb::normalSpans(p);
    CHECK(none.ok() && none.value().empty());
    CHECK(countIn(p, "SELECT count(*) FROM auto_calc WHERE stage = 'after'") == 2);
    checkAutoMatches(p);

    // Utan någon rad i auto_mode för före blir efter också utan rad.
    CHECK(p.local().exec("DELETE FROM auto_mode WHERE stage = 'before'").ok());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    CHECK(countIn(p, "SELECT count(*) FROM auto_mode WHERE stage = 'after'") == 0);
}

// Synkningen efter varje sorts ändring: stolpar, anteckning och sträckans läsning följer
// tabellen, id:na står kvar, och bara det som ändrats får ny modified_utc.
void testAutoCalcsSync()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Automatisk synk", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    const std::string dummy = "2000-01-01T00:00:00Z";
    const auto freeze = [&]() {
        CHECK(p.local().exec("UPDATE normal_span SET modified_utc = '" + dummy + "'").ok());
        CHECK(p.local().exec("UPDATE line_calc SET modified_utc = '" + dummy + "'").ok());
    };

    CHECK(projectdb::setPoles(p, Stage::Before, annexRows()).ok());
    auto idle = projectdb::normalSpans(p);
    CHECK(idle.ok() && idle.value().empty());
    CHECK(countIn(p, "SELECT count(*) FROM auto_calc") == 0);
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());

    // Två automatiska beräkningar först i listan, med stolpar, anteckning och rader.
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && spans.value().size() == 2 && autoCount(spans.value()) == 2);
    if (!spans.ok() || spans.value().size() != 2)
        return;
    const projectdb::NormalSpan& phase = spans.value()[0];
    const projectdb::NormalSpan& top = spans.value()[1];
    CHECK(phase.id > 0 && top.id > 0 && phase.id != top.id);
    CHECK(phase.automatic && phase.automatic->wire == Wire::Phase && phase.automatic->stage == Stage::Before);
    CHECK(top.automatic && top.automatic->wire == Wire::TopLeft);
    CHECK(phase.note == "Automatisk · Stolptabell före · faslinan ST0102–ST0107");
    CHECK(top.note == "Automatisk · Stolptabell före · topplinorna ST0101–ST0108");
    CHECK(phase.docKeys.size() == 1 && phase.docKeys[0] == "ns_calc_phase_before");
    CHECK(top.docKeys.size() == 1 && top.docKeys[0] == "ns_calc_top_left_before");
    CHECK(phase.poles.size() == 6 && top.poles.size() == 8);
    CHECK(phase.automatic && phase.automatic->firstRow == 2 && phase.automatic->lastRow == 7);
    CHECK(phase.automatic && phase.automatic->issue.empty());
    CHECK(phase.limits.longest == 1.5 && phase.limits.shortest == 0.5 && phase.limits.adjacent == 2.5);
    const auto phaseCalc = projectdb::calculateSpan(phase);
    const auto topCalc = projectdb::calculateSpan(top);
    CHECK(phaseCalc.result && closeTo(phaseCalc.result->an, 315.2) && closeTo(phaseCalc.result->anExact, 315.1557));
    CHECK(topCalc.result && closeTo(topCalc.result->an, 313.8));
    checkAutoMatches(p);

    // Linberäkningarna: automatiska först, kopplade till sin rad, med förvalen som indata.
    auto calcs = projectdb::lineCalcs(p);
    CHECK(calcs.ok() && calcs.value().size() == 2);
    if (calcs.ok() && calcs.value().size() == 2) {
        const projectdb::LineCalc& lc = calcs.value()[0];
        CHECK(lc.automatic && lc.automatic->wire == Wire::Phase);
        CHECK(lc.docSource == "line_calc_phase_before");
        CHECK(lc.docKeys.size() == 1 && lc.docKeys[0] == "line_calc_phase_before");
        CHECK(lc.note == phase.note);
        checkSameInput(lc.input, linecalc::newLineInput());
        auto docs = projectdb::docLineSources(p);
        CHECK(docs.ok());
        if (docs.ok()) {
            bool found = false;
            for (const auto& [key, an] : docs.value().normalSpans)
                if (key == "ns_calc_phase_before") {
                    found = an.has_value() && closeTo(*an, 315.2);
                }
            CHECK(found);
            CHECK(std::find(docs.value().autoSpanKeys.begin(), docs.value().autoSpanKeys.end(),
                            "ns_calc_phase_before") != docs.value().autoSpanKeys.end());
            const projectdb::ResolvedLineInput r = projectdb::resolveLineInput(lc.input, lc.docSource, docs.value());
            CHECK(r.input.normalSpanM && closeTo(*r.input.normalSpanM, 315.2));
            CHECK(hasSource(r, projectdb::LineSourceField::NormalSpan, "ns_calc_phase_before"));
        }
    }

    // ST0104 = 365 och ST0105 = 295 ger aₙ 316,8 och 315,0 och ny modified_utc. Id:na står kvar.
    freeze();
    std::vector<poletable::PoleRow> rows = annexRows();
    rows[4].spanM = "365";
    rows[5].spanM = "295";
    CHECK(projectdb::setPoles(p, Stage::Before, rows).ok());
    auto changed = projectdb::normalSpans(p);
    CHECK(changed.ok() && changed.value().size() == 2);
    if (changed.ok() && changed.value().size() == 2) {
        CHECK(changed.value()[0].id == phase.id && changed.value()[1].id == top.id);
        const auto c0 = projectdb::calculateSpan(changed.value()[0]);
        const auto c1 = projectdb::calculateSpan(changed.value()[1]);
        CHECK(c0.result && closeTo(c0.result->an, 316.8));
        CHECK(c1.result && closeTo(c1.result->an, 315.0));
        CHECK(changed.value()[0].modifiedUtc != dummy && changed.value()[1].modifiedUtc != dummy);
        CHECK(changed.value()[0].createdUtc == phase.createdUtc);
    }
    checkAutoMatches(p);

    // Bara Av, Ah, N, E och LKL ändras: stolparna är desamma och modified_utc rörs inte.
    freeze();
    rows[3].av = "999";
    rows[3].lkl = "ändrad åäö";
    rows[2].north = "1.5";
    CHECK(projectdb::setPoles(p, Stage::Before, rows).ok());
    auto quiet = projectdb::normalSpans(p);
    CHECK(quiet.ok() && quiet.value().size() == 2);
    if (quiet.ok() && quiet.value().size() == 2)
        CHECK(quiet.value()[0].modifiedUtc == dummy && quiet.value()[1].modifiedUtc == dummy);
    auto quietCalcs = projectdb::lineCalcs(p);
    CHECK(quietCalcs.ok() && quietCalcs.value().size() == 2 && quietCalcs.value()[0].modifiedUtc == dummy);
    checkAutoMatches(p);

    // En rad före sträckan ändras: inga ändrade stolpar, men sträckans rader flyttas om en rad
    // sätts in före. Raden flyttar sträckan ett steg, och bara firstRow och lastRow skiljer.
    freeze();
    std::vector<poletable::PoleRow> shifted = rows;
    shifted.insert(shifted.begin(), poleRow("ST0099", "", "", "", "", "", "", ""));
    CHECK(projectdb::setPoles(p, Stage::Before, shifted).ok());
    auto moved = projectdb::normalSpans(p);
    CHECK(moved.ok() && moved.value().size() == 2);
    if (moved.ok() && moved.value().size() == 2) {
        CHECK(moved.value()[0].automatic && moved.value()[0].automatic->firstRow == 3 &&
              moved.value()[0].automatic->lastRow == 8);
        CHECK(moved.value()[0].modifiedUtc == dummy);
    }
    checkAutoMatches(p);
    CHECK(projectdb::setPoles(p, Stage::Before, rows).ok());

    // En ny sträcka ger nya stolpar och en ny anteckning.
    freeze();
    projectdb::AutoSettings s = standardSettings();
    s.ranges[0] = {"ST0103", "ST0106"};
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());
    auto ranged = projectdb::normalSpans(p);
    CHECK(ranged.ok() && ranged.value().size() == 2);
    if (ranged.ok() && ranged.value().size() == 2) {
        CHECK(ranged.value()[0].id == phase.id);
        CHECK(ranged.value()[0].poles.size() == 4);
        CHECK(ranged.value()[0].note == "Automatisk · Stolptabell före · faslinan ST0103–ST0106");
        CHECK(ranged.value()[0].modifiedUtc != dummy);
        CHECK(ranged.value()[1].modifiedUtc == dummy);
    }
    auto rangedCalc = projectdb::lineCalcs(p);
    CHECK(rangedCalc.ok() && rangedCalc.value().size() == 2 &&
          rangedCalc.value()[0].note == "Automatisk · Stolptabell före · faslinan ST0103–ST0106" &&
          rangedCalc.value()[0].modifiedUtc != dummy && rangedCalc.value()[1].modifiedUtc == dummy);
    checkAutoMatches(p);

    // Ett fel i sträckan ger issue, inga stolpar och felet ur calculateSpan. Rättad kommer stolparna tillbaka.
    s.ranges[0] = {"ST0102", "ST0199"};
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());
    auto broken = projectdb::normalSpans(p);
    CHECK(broken.ok() && broken.value().size() == 2);
    if (broken.ok() && broken.value().size() == 2) {
        const projectdb::NormalSpan& b = broken.value()[0];
        CHECK(b.id == phase.id && b.poles.empty());
        CHECK(b.automatic && b.automatic->issue == "Stolpnr ST0199 finns inte i Stolptabell före.");
        CHECK(b.automatic && b.automatic->firstRow == -1 && b.automatic->lastRow == -1);
        const auto calc = projectdb::calculateSpan(b);
        CHECK(!calc.result && calc.issues.size() == 1 && calc.issues[0].message == b.automatic->issue);
        CHECK(calc.issues.size() == 1 && calc.issues[0].poleIndex == -1);
    }
    checkAutoMatches(p);
    s.ranges[0] = {"ST0102", "ST0107"};
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());
    auto fixed = projectdb::normalSpans(p);
    CHECK(fixed.ok() && fixed.value().size() == 2 && fixed.value()[0].poles.size() == 6);
    checkAutoMatches(p);

    // En egen lina på Topplina höger ger en tredje automatisk beräkning med felet "Välj ...".
    CHECK(projectdb::setDocConductor(p, projectdb::kTopRightConductorKey, curlew()).ok());
    auto three = projectdb::normalSpans(p);
    CHECK(three.ok() && autoCount(three.value()) == 3);
    if (three.ok()) {
        const projectdb::NormalSpan* right = findAutoSpan(three.value(), Stage::Before, Wire::TopRight);
        CHECK(right != nullptr && right->poles.empty());
        if (right && right->automatic) {
            CHECK(right->automatic->issue == "Välj var topplina höger börjar och slutar.");
            CHECK(right->docKeys.size() == 1 && right->docKeys[0] == "ns_calc_top_right_before");
            CHECK(right->note == "Automatisk · Stolptabell före · topplina höger, sträckan är inte vald");
        }
        const projectdb::NormalSpan* left = findAutoSpan(three.value(), Stage::Before, Wire::TopLeft);
        CHECK(left != nullptr && left->note == "Automatisk · Stolptabell före · topplina vänster ST0101–ST0108");
    }
    CHECK(countIn(p, "SELECT count(*) FROM auto_calc") == 3);
    checkAutoMatches(p);

    // Samma tar bort den tredje, men raden i auto_calc står kvar med sina id:n.
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kTopRightConductorKey),
                                     std::string(projectdb::kSameConductor), ""})
              .ok());
    auto back = projectdb::normalSpans(p);
    CHECK(back.ok() && autoCount(back.value()) == 2);
    if (back.ok())
        CHECK(findAutoSpan(back.value(), Stage::Before, Wire::TopLeft) != nullptr &&
              findAutoSpan(back.value(), Stage::Before, Wire::TopLeft)->note ==
                  "Automatisk · Stolptabell före · topplinorna ST0101–ST0108");
    CHECK(countIn(p, "SELECT count(*) FROM auto_calc") == 3);
    checkAutoMatches(p);
    const Reserved right = reservedIds(p, Stage::Before, Wire::TopRight);
    CHECK(right.exists);

    // Läget av: raderna i normal_span och line_calc är borta, raderna i auto_calc finns kvar.
    const Reserved phaseIds = reservedIds(p, Stage::Before, Wire::Phase);
    const Reserved topIds = reservedIds(p, Stage::Before, Wire::TopLeft);
    CHECK(phaseIds.spanId == phase.id && topIds.spanId == top.id);
    s.enabled = false;
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());
    auto gone = projectdb::normalSpans(p);
    CHECK(gone.ok() && gone.value().empty());
    auto goneCalcs = projectdb::lineCalcs(p);
    CHECK(goneCalcs.ok() && goneCalcs.value().empty());
    CHECK(countIn(p, "SELECT count(*) FROM normal_span") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span_pole") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc_case") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM auto_calc") == 3);
    checkAutoMatches(p);

    // En ny vanlig beräkning medan läget är av får ett id över alla reserverade.
    projectdb::NormalSpan ordinary;
    ordinary.poles = exampleC();
    auto ordinarySpan = projectdb::saveNormalSpan(p, ordinary);
    CHECK(ordinarySpan.ok());
    if (ordinarySpan.ok())
        CHECK(ordinarySpan.value() > std::max({phaseIds.spanId, topIds.spanId, right.spanId}));
    auto ordinaryCalc = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New)));
    CHECK(ordinaryCalc.ok());
    if (ordinaryCalc.ok())
        CHECK(ordinaryCalc.value() > std::max({phaseIds.calcId, topIds.calcId, right.calcId}));

    // Läget på igen: samma id och värden ur tabellen som den är nu, de vanliga efter de automatiska.
    rows[6].spanM = "300";
    CHECK(projectdb::setPoles(p, Stage::Before, rows).ok());
    s.enabled = true;
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());
    auto again = projectdb::normalSpans(p);
    CHECK(again.ok() && again.value().size() == 3 && autoCount(again.value()) == 2);
    if (again.ok() && again.value().size() == 3) {
        CHECK(again.value()[0].id == phase.id && again.value()[1].id == top.id);
        CHECK(!again.value()[2].automatic && ordinarySpan.ok() && again.value()[2].id == ordinarySpan.value());
        CHECK(again.value()[0].poles.size() == 6 && again.value()[0].poles[4].lengthM == 300.0);
        const auto c0 = projectdb::calculateSpan(again.value()[0]);
        CHECK(c0.result && !closeTo(c0.result->an, 316.8));
    }
    auto againCalcs = projectdb::lineCalcs(p);
    CHECK(againCalcs.ok() && againCalcs.value().size() == 3);
    if (againCalcs.ok() && againCalcs.value().size() == 3) {
        CHECK(againCalcs.value()[0].id == phaseIds.calcId && againCalcs.value()[1].id == topIds.calcId);
        CHECK(!againCalcs.value()[2].automatic);
    }
    checkAutoMatches(p);
}

// En lagrad normalspannsberäkning och en kopplad linberäkning på de tagna raderna vilar medan
// läget är på, och är tillbaka oförändrade när läget är av.
void testAutoDormantLinks()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Vilande kopplingar", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setPoles(p, Stage::Before, annexRows()).ok());
    projectdb::NormalSpan stored;
    stored.note = "Lagrad åäö";
    stored.poles = exampleC();
    auto spanId = projectdb::saveNormalSpan(p, stored, "ns_calc_phase_before");
    auto calcId = projectdb::saveLineCalc(p, linkedCalc("line_calc_phase_before"));
    CHECK(spanId.ok() && calcId.ok());
    if (!spanId.ok() || !calcId.ok())
        return;
    CHECK(projectdb::setDocValue(p, {"ns_calc_top_left_before", "330", "Manuell åäö"}).ok());
    CHECK(projectdb::setDocValue(p, {"tension_phase", "90", ""}).ok());

    // Utan läget visar raderna de lagrade beräkningarna, och aₙ är exempel C:s.
    auto span = projectdb::normalSpan(p, spanId.value());
    CHECK(span.ok() && span.value() && span.value()->docKeys == std::vector<std::string>{"ns_calc_phase_before"});
    CHECK(readCalc(p, calcId.value()).docKeys == std::vector<std::string>{"line_calc_phase_before"});
    const auto exampleCSpan = ancalc::calculateNormalSpan(exampleC(), {});
    auto plainDocs = projectdb::docLineSources(p);
    CHECK(plainDocs.ok() && plainDocs.value().autoSpanKeys.empty());
    if (plainDocs.ok() && exampleCSpan.result) {
        bool found = false;
        for (const auto& [key, an] : plainDocs.value().normalSpans)
            if (key == "ns_calc_phase_before")
                found = an && closeTo(*an, exampleCSpan.result->an);
        CHECK(found);
    }

    // Med läget på har de lagrade beräkningarna inga rader, men kopplingarna finns kvar i tabellerna.
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
    span = projectdb::normalSpan(p, spanId.value());
    CHECK(span.ok() && span.value() && span.value()->docKeys.empty() && !span.value()->automatic);
    CHECK(readCalc(p, calcId.value()).docKeys.empty());
    CHECK(countIn(p, "SELECT count(*) FROM doc_normal_span WHERE doc_key = 'ns_calc_phase_before'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM doc_line_calc WHERE doc_key = 'line_calc_phase_before'") == 1);
    auto autoDocs = projectdb::docLineSources(p);
    CHECK(autoDocs.ok());
    if (autoDocs.ok()) {
        int count = 0;
        for (const auto& [key, an] : autoDocs.value().normalSpans)
            if (key == "ns_calc_phase_before") {
                ++count;
                CHECK(an && closeTo(*an, 315.2));
            }
        CHECK(count == 1);
        CHECK(autoDocs.value().autoSpanKeys.size() == 2);
    }

    // Tillåtet: spara den lagrade kopplade beräkningen och sätta ett värde på en tagen rad.
    projectdb::LineCalc lc = readCalc(p, calcId.value());
    lc.note = "Ändrad åäö";
    CHECK(projectdb::saveLineCalc(p, lc).ok());
    CHECK(readCalc(p, calcId.value()).note == "Ändrad åäö");
    CHECK(projectdb::setDocValue(p, {"ns_calc_top_left_before", "335", "Manuell åäö"}).ok());
    checkAutoMatches(p);

    // Med läget av är kopplingarna och värdet tillbaka, oförändrade.
    projectdb::AutoSettings off = standardSettings();
    off.enabled = false;
    CHECK(projectdb::setAutoSettings(p, Stage::Before, off).ok());
    span = projectdb::normalSpan(p, spanId.value());
    CHECK(span.ok() && span.value() && span.value()->docKeys == std::vector<std::string>{"ns_calc_phase_before"});
    CHECK(readCalc(p, calcId.value()).docKeys == std::vector<std::string>{"line_calc_phase_before"});
    auto values = projectdb::docValues(p);
    CHECK(values.ok());
    if (values.ok()) {
        bool found = false;
        for (const auto& v : values.value())
            if (v.key == "ns_calc_top_left_before")
                found = v.value == "335" && v.reference == "Manuell åäö";
        CHECK(found);
    }
    checkAutoMatches(p);
}

// Varje spärr i planen 7.5 ger Invalid med sin text, och revisionen och raderna är oförändrade.
void testAutoGuards()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Spärrar", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setPoles(p, Stage::Before, annexRows()).ok());
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    projectdb::NormalSpan ordinary;
    ordinary.poles = exampleC();
    auto ordinarySpan = projectdb::saveNormalSpan(p, ordinary);
    auto ordinaryCalc = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New)));
    CHECK(ordinarySpan.ok() && ordinaryCalc.ok());
    if (!ordinarySpan.ok() || !ordinaryCalc.ok())
        return;
    const Reserved phase = reservedIds(p, Stage::Before, Wire::Phase);
    const Reserved afterPhase = reservedIds(p, Stage::After, Wire::Phase);
    CHECK(phase.exists && afterPhase.exists);

    const std::string t1 = "Den automatiska beräkningen räknas ur Stolptabell före och kan inte ändras.";
    const std::string t1After = "Den automatiska beräkningen räknas ur Stolptabell efter och kan inte ändras.";
    const std::string t2 =
        "Den automatiska beräkningen kan inte tas bort. Stäng av automatiskt läge i Stolptabell före.";
    const std::string t2After =
        "Den automatiska beräkningen kan inte tas bort. Stäng av automatiskt läge i Stolptabell efter.";
    const std::string t3 = "Raden visar en automatisk beräkning ur Stolptabell före. Stäng av automatiskt "
                           "läge där för att koppla en annan beräkning.";
    const std::string t3After = "Raden visar en automatisk beräkning ur Stolptabell efter. Stäng av "
                                "automatiskt läge där för att koppla en annan beräkning.";

    const auto revision = p.revision();
    const auto spanCount = countIn(p, "SELECT count(*) FROM normal_span");
    const auto calcCount = countIn(p, "SELECT count(*) FROM line_calc");
    const auto checkInvalid = [&](const core::Result<void>& r, const std::string& text) {
        CHECK(!r.ok() && r.error().code == ErrorCode::Invalid);
        if (!r.ok())
            CHECK(r.error().message == text);
        CHECK(p.revision() == revision);
        CHECK(countIn(p, "SELECT count(*) FROM normal_span") == spanCount);
        CHECK(countIn(p, "SELECT count(*) FROM line_calc") == calcCount);
    };
    const auto checkInvalidId = [&](const core::Result<std::int64_t>& r, const std::string& text) {
        CHECK(!r.ok() && r.error().code == ErrorCode::Invalid);
        if (!r.ok())
            CHECK(r.error().message == text);
        CHECK(p.revision() == revision);
    };

    // T1: ändra en automatisk beräkning.
    projectdb::NormalSpan edit = *projectdb::normalSpan(p, phase.spanId).value();
    edit.note = "Ändrad";
    checkInvalidId(projectdb::saveNormalSpan(p, edit), t1);
    checkInvalid(projectdb::linkNormalSpan(p, phase.spanId, "ns_calc_top_right_before"), t1);
    projectdb::LineCalc editCalc = readCalc(p, phase.calcId);
    editCalc.note = "Ändrad";
    checkInvalidId(projectdb::saveLineCalc(p, editCalc), t1);
    checkInvalid(projectdb::linkLineCalc(p, phase.calcId, "line_calc_phase_before"), t1);
    checkInvalid(projectdb::detachLineCalc(p, phase.calcId), t1);
    edit.id = afterPhase.spanId;
    checkInvalidId(projectdb::saveNormalSpan(p, edit), t1After);

    // T2: ta bort en automatisk beräkning.
    checkInvalid(projectdb::removeNormalSpan(p, phase.spanId), t2);
    checkInvalid(projectdb::removeLineCalc(p, phase.calcId), t2);
    checkInvalid(projectdb::removeNormalSpan(p, afterPhase.spanId), t2After);
    checkInvalid(projectdb::removeLineCalc(p, afterPhase.calcId), t2After);

    // T3: koppla om en tagen rad.
    projectdb::NormalSpan fresh;
    fresh.poles = exampleC();
    checkInvalidId(projectdb::saveNormalSpan(p, fresh, "ns_calc_phase_before"), t3);
    checkInvalidId(projectdb::saveNormalSpan(p, fresh, "ns_calc_phase_after"), t3After);
    checkInvalid(projectdb::linkNormalSpan(p, ordinarySpan.value(), "ns_calc_phase_before"), t3);
    checkInvalid(projectdb::unlinkDocRow(p, "ns_calc_phase_before"), t3);
    checkInvalid(projectdb::unlinkDocRow(p, "line_calc_top_left_before"), t3);
    checkInvalidId(projectdb::saveLineCalc(p, linkedCalc("line_calc_phase_before")), t3);
    checkInvalidId(projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New)),
                                           "line_calc_phase_before"),
                   t3);
    checkInvalid(projectdb::linkLineCalc(p, ordinaryCalc.value(), "line_calc_phase_after"), t3After);

    // Raden för topplina höger är inte tagen med Samma, och en vanlig beräkning går att koppla dit.
    CHECK(projectdb::linkNormalSpan(p, ordinarySpan.value(), "ns_calc_top_right_before").ok());
    CHECK(projectdb::unlinkDocRow(p, "ns_calc_top_right_before").ok());

    // Spärrarna gäller de reserverade id:na också när läget är av.
    projectdb::AutoSettings off = standardSettings();
    off.enabled = false;
    CHECK(projectdb::setAutoSettings(p, Stage::Before, off).ok());
    CHECK(countIn(p, "SELECT count(*) FROM normal_span WHERE id = " + std::to_string(phase.spanId)) == 0);
    const auto revisionOff = p.revision();
    auto removed = projectdb::removeNormalSpan(p, phase.spanId);
    CHECK(!removed.ok() && removed.error().code == ErrorCode::Invalid && removed.error().message == t2);
    auto removedCalc = projectdb::removeLineCalc(p, phase.calcId);
    CHECK(!removedCalc.ok() && removedCalc.error().code == ErrorCode::Invalid);
    CHECK(p.revision() == revisionOff);
    // Och raden är fri att koppla när läget är av.
    CHECK(projectdb::linkNormalSpan(p, ordinarySpan.value(), "ns_calc_phase_before").ok());
}

// En sträcka till en stolpe som saknas ger issue och inget aₙ, och upplösningen säger var det rättas.
void testAutoIssue()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Sträckfel", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setPoles(p, Stage::Before, annexRows()).ok());
    projectdb::AutoSettings s = standardSettings();
    s.ranges[0] = {"ST0102", "ST0199"};
    CHECK(projectdb::setAutoSettings(p, Stage::Before, s).ok());

    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && !spans.value().empty());
    if (!spans.ok() || spans.value().empty())
        return;
    const projectdb::NormalSpan& phase = spans.value()[0];
    CHECK(phase.automatic && phase.automatic->issue == "Stolpnr ST0199 finns inte i Stolptabell före.");
    CHECK(phase.poles.empty());

    auto docs = projectdb::docLineSources(p);
    CHECK(docs.ok());
    if (!docs.ok())
        return;
    bool found = false;
    for (const auto& [key, an] : docs.value().normalSpans)
        if (key == "ns_calc_phase_before") {
            found = true;
            CHECK(!an.has_value());
        }
    CHECK(found);
    auto calcs = projectdb::lineCalcs(p);
    CHECK(calcs.ok() && !calcs.value().empty());
    if (!calcs.ok() || calcs.value().empty())
        return;
    const projectdb::LineCalc& lc = calcs.value()[0];
    const projectdb::ResolvedLineInput r = projectdb::resolveLineInput(lc.input, lc.docSource, docs.value());
    const linecalc::LineIssue* issue = issueFor(r.issues, linecalc::LineField::NormalSpan);
    CHECK(issue != nullptr);
    if (issue)
        CHECK(issue->message == "Faslina normalspannsberäkning före ombyggnad har fel och ger inget aₙ. "
                                "Rätta sträckan eller stolparna i Stolptabell före.");
    CHECK(!r.input.normalSpanM.has_value());
}

// Skapar projektfilen som v0.4.0 hade den: steg 1 till 4, user_version 4 och uppgifter i alla
// tabeller. Namnet är åäö-v040. Stolptabell före har tre rader med tio decimaler.
bool writeV040Project(const std::string& path)
{
    db::OpenOptions o;
    o.mode = db::OpenMode::CreateNew;
    auto d = db::Database::open(path, o);
    CHECK(d.ok());
    if (!d.ok())
        return false;
    const std::string head =
        "PRAGMA application_id = " + std::to_string(projectdb::kApplicationId) +
        "; PRAGMA user_version = 4; "
        "CREATE TABLE project (id INTEGER PRIMARY KEY CHECK (id = 1), name TEXT NOT NULL, "
        "created_utc TEXT NOT NULL, created_with TEXT NOT NULL); ";
    bool ok = d.value().exec(head).ok();
    ok = ok && d.value().exec(std::string(projectdb::dev::kStep2)).ok();
    ok = ok && d.value().exec(std::string(projectdb::dev::kStep3)).ok();
    ok = ok && d.value().exec(std::string(projectdb::dev::kStep4)).ok();
    const std::string data = R"sql(
INSERT INTO project VALUES (1, 'åäö-v040', '2026-11-26T12:00:00Z', 'Kalkyl 0.4.0');
INSERT INTO doc_value(key, value, reference) VALUES
    ('tension_phase', '90', 'Ref åäö'),
    ('temp_max', '50', '');
INSERT INTO normal_span(id, note, limit_longest, limit_shortest, limit_adjacent, limit_local_min,
                        limit_local_max, created_utc, modified_utc)
VALUES (1, 'Exempel C åäö', 1.6, 0.4, 2.2, 0.9, 1.2, '2026-11-26T12:00:00Z', '2026-11-26T12:00:00Z');
INSERT INTO normal_span_pole(span_id, position, pole, length_m, height_m) VALUES
    (1, 0, 'P0', 250, 10), (1, 1, 'P1', 300, 20), (1, 2, 'P2', 200, 15), (1, 3, 'P3', 400, 30);
INSERT INTO doc_normal_span(doc_key, span_id) VALUES ('ns_calc_phase_before', 1);
INSERT INTO line_calc(id, note, doc_source, created_utc, modified_utc)
VALUES (1, 'Linberäkning åäö', 'line_calc_phase_after', '2026-11-26T12:00:00Z', '2026-11-26T12:00:00Z');
WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 15)
INSERT INTO line_calc_case(calc_id, case_id) SELECT 1, i FROM n;
INSERT INTO doc_line_calc(doc_key, calc_id) VALUES ('line_calc_phase_after', 1);
INSERT INTO pole_before(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl) VALUES
    (0, 'ST0378', '363', '362', '348', '6512240.8500000000', '412181.98', '44.19', '255/262'),
    (1, 'Åkerö-ÄÖ', NULL, '-12.5', '0', NULL, NULL, NULL, ''),
    (2, 'ST0381', '44.10', NULL, NULL, '6511247.0800000000', '411804.35', '30.01', '262/262');
)sql";
    ok = ok && d.value().exec(data).ok();
    CHECK(ok);
    return ok;
}

// Kontrollerar att allt som v0.4.0-filen innehöll finns kvar. Med läget på visar de tagna raderna
// automatiska beräkningar, så den lagrade linberäkningen och normalspannet har inga rader då.
void checkV040Data(projectdb::ProjectDb& p, bool autoOn)
{
    CHECK(p.info().name == "åäö-v040");
    CHECK(p.info().createdWith == "Kalkyl 0.4.0");
    auto values = projectdb::docValues(p);
    CHECK(values.ok() && values.value().size() == 2);
    if (values.ok()) {
        for (const auto& v : values.value()) {
            if (v.key == "tension_phase")
                CHECK(v.value == "90" && v.reference == "Ref åäö");
            else if (v.key == "temp_max")
                CHECK(v.value == "50");
            else
                CHECK(false);
        }
    }
    auto span = projectdb::normalSpan(p, 1);
    CHECK(span.ok() && span.value().has_value());
    if (span.ok() && span.value()) {
        CHECK(span.value()->note == "Exempel C åäö" && span.value()->poles.size() == 4);
        CHECK(span.value()->limits.longest == 1.6 && span.value()->limits.localMax == 1.2);
        CHECK(span.value()->docKeys.size() == 1 && span.value()->docKeys[0] == "ns_calc_phase_before");
        CHECK(!span.value()->automatic);
    }
    const projectdb::LineCalc lc = readCalc(p, 1);
    CHECK(lc.note == "Linberäkning åäö" && lc.docSource == "line_calc_phase_after" && !lc.automatic);
    if (autoOn)
        CHECK(lc.docKeys.empty());
    else
        CHECK(lc.docKeys.size() == 1 && lc.docKeys[0] == "line_calc_phase_after");
    CHECK(countIn(p, "SELECT count(*) FROM line_calc_case WHERE calc_id = 1") == 15);
    CHECK(countIn(p, "SELECT count(*) FROM doc_line_calc") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM doc_normal_span") == 1);
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value() == tenDecimalRows());
    if (before.ok() && before.value().size() == 3)
        CHECK(before.value()[0].north == "6512240.8500000000" && before.value()[2].av == "44.10");
}

// Ett projekt som v0.4.0 hade det migreras till steg 5: allt gammalt finns kvar, Stolptabell efter
// är tom, läget är av utan automatiska beräkningar, och med läget på finns de automatiska
// beräkningarna kvar med samma id efter publicering och ny öppning.
void testMigrateFromV040()
{
    const std::string path = join(g_share, "Från 0.4.0.kalkyl");
    if (!writeV040Project(path))
        return;
    Reserved phaseIds;
    {
        auto opened = projectdb::ProjectDb::open(path, options());
        CHECK(opened.ok());
        if (!opened.ok()) {
            std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
            return;
        }
        projectdb::ProjectDb& p = opened.value();
        CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
        CHECK(countIn(p, kSchemaTablesSql) == 25);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import") == 0);
        {
            auto none = projectdb::lastPoleImport(p);
            CHECK(none.ok() && !none.value().has_value());
        }
        checkV040Data(p, false);
        auto after = projectdb::poles(p, Stage::After);
        CHECK(after.ok() && after.value().empty());
        for (Stage stage : {Stage::Before, Stage::After}) {
            auto settings = projectdb::autoSettings(p, stage);
            CHECK(settings.ok() && settings.value() == projectdb::AutoSettings{});
        }
        CHECK(countIn(p, "SELECT count(*) FROM auto_calc") == 0);
        CHECK(countIn(p, "SELECT count(*) FROM auto_mode") == 0);
        auto spans = projectdb::normalSpans(p);
        CHECK(spans.ok() && spans.value().size() == 1 && autoCount(spans.value()) == 0);

        // Läget på i efter med bilaga A: de gamla raderna på efterraden vilar.
        CHECK(projectdb::setPoles(p, Stage::After, annexRows()).ok());
        CHECK(projectdb::setAutoSettings(p, Stage::After, standardSettings()).ok());
        checkV040Data(p, true);
        checkAutoMatches(p);
        phaseIds = reservedIds(p, Stage::After, Wire::Phase);
        CHECK(phaseIds.exists && phaseIds.spanId > 1 && phaseIds.calcId > 1);
        CHECK(publishNow(p));
        p.close();
    }
    CHECK(scalar(path, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(scalar(path, "SELECT count(*) FROM project WHERE name = 'åäö-v040'") == 1);
    CHECK(scalar(path, "SELECT count(*) FROM pole_before") == 3);
    CHECK(scalar(path, "SELECT count(*) FROM pole_after") == 10);
    CHECK(scalar(path, "SELECT count(*) FROM auto_calc") == 2);
    CHECK(scalar(path, "SELECT count(*) FROM normal_span") == 3);
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    projectdb::ProjectDb& p = reopened.value();
    checkV040Data(p, true);
    checkAutoMatches(p);
    const Reserved again = reservedIds(p, Stage::After, Wire::Phase);
    CHECK(again.exists && again.spanId == phaseIds.spanId && again.calcId == phaseIds.calcId);
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && autoCount(spans.value()) == 2);
    if (spans.ok() && !spans.value().empty())
        CHECK(spans.value()[0].id == phaseIds.spanId && spans.value()[0].poles.size() == 6);

    // Läget av ger tillbaka de gamla kopplingarna, och läget på igen samma id.
    projectdb::AutoSettings off = standardSettings();
    off.enabled = false;
    CHECK(projectdb::setAutoSettings(p, Stage::After, off).ok());
    checkV040Data(p, false);
    CHECK(projectdb::setAutoSettings(p, Stage::After, standardSettings()).ok());
    const Reserved third = reservedIds(p, Stage::After, Wire::Phase);
    CHECK(third.spanId == phaseIds.spanId && third.calcId == phaseIds.calcId);
    checkAutoMatches(p);
}

// Ett projekt som skapades med steg 5 men före steg 6 (user_version 5 och bara steg 5:s tabeller,
// utan importens rådata) migreras till steg 6: allt finns kvar, också Stolptabell efter och
// inställningen för automatiskt läge, och de fyra pole_import-tabellerna finns och är tomma.
void testMigrateFromStep5()
{
    const std::string path = join(g_share, "Från steg 5.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 5;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl)
VALUES (0, 'ST0378', '363', NULL, '348', NULL, NULL, '44.19', '255/262');
INSERT INTO auto_mode(stage, enabled, phase_from, phase_to) VALUES ('before', 0, 'ST0378', 'ST0381');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 5);
    CHECK(scalar(path, "SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name LIKE 'pole_import%'") == 0);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell") == 0);
    auto none = projectdb::lastPoleImport(p);
    CHECK(none.ok() && !none.value().has_value());
    checkV040Data(p, false);
    auto after = projectdb::poles(p, Stage::After);
    CHECK(after.ok() && after.value().size() == 1 && after.value()[0].pole == "ST0378" &&
          after.value()[0].spanM == "348");
    auto settings = projectdb::autoSettings(p, Stage::Before);
    CHECK(settings.ok() && !settings.value().enabled && settings.value().ranges[0].fromPole == "ST0378" &&
          settings.value().ranges[0].toPole == "ST0381");
}

// Ett projekt från v0.5.0 (steg 1–6, user_version 6) migreras till steg 7: pole_after får Av Fas2
// och Fas3 med Av:s värde på varje rad (NULL förblir tomt), allt annat finns kvar, och Av per fas
// går att spara och läsa tillbaka. copyBeforeToAfter ger Av i alla tre faserna.
void testMigrateFromStep6()
{
    const std::string path = join(g_share, "Från steg 6.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 6;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl)
VALUES (0, 'ST0378', '363', NULL, '348', NULL, NULL, '44.19', '255/262'),
       (1, 'ST0379', NULL, '12', '320', NULL, NULL, '41.5', '');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 6);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    checkV040Data(p, false);
    auto after = projectdb::poles(p, Stage::After);
    CHECK(after.ok() && after.value().size() == 2);
    if (after.ok() && after.value().size() == 2) {
        const auto& a = after.value();
        CHECK(a[0].pole == "ST0378" && a[0].av == "363" && a[0].av2 == "363" && a[0].av3 == "363");
        CHECK(a[0].spanM == "348" && a[0].lkl == "255/262");
        CHECK(a[1].pole == "ST0379" && a[1].av.empty() && a[1].av2.empty() && a[1].av3.empty() && a[1].ah == "12");
    }

    // Av per fas sparas och läses tillbaka, och före får inga faser.
    std::vector<poletable::PoleRow> rows = after.ok() ? after.value() : std::vector<poletable::PoleRow>{};
    if (!rows.empty()) {
        rows[0].av2 = "370.5";
        rows[0].av3 = "";
        CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
        auto back = projectdb::poles(p, Stage::After);
        CHECK(back.ok() && back.value() == rows);
    }
    auto bad = projectdb::setPoles(p, Stage::After, {poletable::PoleRow{"X1", "1", "", "", "", "", "", "", "abc", ""}});
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);

    // Kopieringen från före ger Av i alla tre faserna.
    CHECK(projectdb::setPolesBefore(p, {poletable::PoleRow{"ST0100", "300.25", "", "", "", "", "", ""}}).ok());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    auto copied = projectdb::poles(p, Stage::After);
    CHECK(copied.ok() && copied.value().size() == 1 && copied.value()[0].av == "300.25" &&
          copied.value()[0].av2 == "300.25" && copied.value()[0].av3 == "300.25");
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value().size() == 1 && before.value()[0].av2.empty());
}

// Skapar projektfilen som v0.3.2 hade den: steg 1 till 3, user_version 3 och uppgifter i alla
// tabeller. Namnet är åäö-v030. Linberäkningen är manuell med förvalen för alla fält utom
// anteckningen, och normalspannet är kopplat till en rad.
bool writeV030Project(const std::string& path)
{
    db::OpenOptions o;
    o.mode = db::OpenMode::CreateNew;
    auto d = db::Database::open(path, o);
    CHECK(d.ok());
    if (!d.ok())
        return false;
    const std::string head =
        "PRAGMA application_id = " + std::to_string(projectdb::kApplicationId) +
        "; PRAGMA user_version = 3; "
        "CREATE TABLE project (id INTEGER PRIMARY KEY CHECK (id = 1), name TEXT NOT NULL, "
        "created_utc TEXT NOT NULL, created_with TEXT NOT NULL); ";
    bool ok = d.value().exec(head).ok();
    ok = ok && d.value().exec(std::string(projectdb::dev::kStep2)).ok();
    ok = ok && d.value().exec(std::string(projectdb::dev::kStep3)).ok();
    const std::string data = R"sql(
INSERT INTO project VALUES (1, 'åäö-v030', '2026-11-26T12:00:00Z', 'Kalkyl 0.3.2');
INSERT INTO doc_value(key, value, reference) VALUES
    ('tension_phase', '90', 'Ref åäö'),
    ('temp_max', '50', '');
INSERT INTO normal_span(id, note, limit_longest, limit_shortest, limit_adjacent, limit_local_min,
                        limit_local_max, created_utc, modified_utc)
VALUES (1, 'Exempel C åäö', 1.6, 0.4, 2.2, 0.9, 1.2, '2026-11-26T12:00:00Z', '2026-11-26T12:00:00Z');
INSERT INTO normal_span_pole(span_id, position, pole, length_m, height_m) VALUES
    (1, 0, 'P0', 250, 10), (1, 1, 'P1', 300, 20), (1, 2, 'P2', 200, 15), (1, 3, 'P3', 400, 30);
INSERT INTO doc_normal_span(doc_key, span_id) VALUES ('ns_calc_phase_before', 1);
INSERT INTO line_calc(id, note, created_utc, modified_utc)
VALUES (1, 'Linberäkning åäö', '2026-11-26T12:00:00Z', '2026-11-26T12:00:00Z');
WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 15)
INSERT INTO line_calc_case(calc_id, case_id) SELECT 1, i FROM n;
INSERT INTO doc_line_calc(doc_key, calc_id) VALUES ('line_calc_phase_after', 1);
)sql";
    ok = ok && d.value().exec(data).ok();
    CHECK(ok);
    return ok;
}

// Kontrollerar att allt som v0.3.2-filen innehöll finns kvar i det öppnade projektet.
void checkV030Data(projectdb::ProjectDb& p)
{
    CHECK(p.info().name == "åäö-v030");
    CHECK(p.info().createdWith == "Kalkyl 0.3.2");
    auto values = projectdb::docValues(p);
    CHECK(values.ok() && values.value().size() == 2);
    if (values.ok()) {
        for (const auto& v : values.value()) {
            if (v.key == "tension_phase")
                CHECK(v.value == "90" && v.reference == "Ref åäö");
            else if (v.key == "temp_max")
                CHECK(v.value == "50");
            else
                CHECK(false);
        }
    }
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && spans.value().size() == 1);
    if (spans.ok() && spans.value().size() == 1) {
        const projectdb::NormalSpan& ns = spans.value()[0];
        CHECK(ns.note == "Exempel C åäö");
        CHECK(ns.poles.size() == 4);
        CHECK(ns.limits.longest == 1.6 && ns.limits.shortest == 0.4 && ns.limits.adjacent == 2.2);
        CHECK(ns.limits.localMin == 0.9 && ns.limits.localMax == 1.2);
        CHECK(ns.docKeys.size() == 1 && ns.docKeys[0] == "ns_calc_phase_before");
    }
    auto calcs = projectdb::lineCalcs(p);
    CHECK(calcs.ok() && calcs.value().size() == 1);
    if (calcs.ok() && calcs.value().size() == 1) {
        const projectdb::LineCalc& lc = calcs.value()[0];
        CHECK(lc.id == 1 && lc.note == "Linberäkning åäö");
        CHECK(lc.docSource.empty());
        CHECK(lc.input.mode == linecalc::CalcMode::New);
        CHECK(!lc.input.conductor.has_value());
        CHECK(lc.input.constants.pi == 3.1416);
        CHECK(lc.docKeys.size() == 1 && lc.docKeys[0] == "line_calc_phase_after");
    }
    CHECK(countIn(p, "SELECT count(*) FROM line_calc_case") == 15);
}

// Ett projekt som v0.3.2 hade det migreras till det senaste steget: allt gammalt finns kvar,
// Stolptabell före är tom och fungerar, och tabellen med tio decimaler finns kvar efter
// publicering och ny öppning.
void testMigrateFromV030()
{
    const std::string path = join(g_share, "Från 0.3.0.kalkyl");
    if (!writeV030Project(path))
        return;
    {
        auto opened = projectdb::ProjectDb::open(path, options());
        CHECK(opened.ok());
        if (!opened.ok()) {
            std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
            return;
        }
        projectdb::ProjectDb& p = opened.value();
        CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
        CHECK(countIn(p, kSchemaTablesSql) == 25);
        checkV030Data(p);
        auto none = projectdb::polesBefore(p);
        CHECK(none.ok() && none.value().empty());
        CHECK(projectdb::setPolesBefore(p, tenDecimalRows()).ok());
        auto back = projectdb::polesBefore(p);
        CHECK(back.ok() && back.value() == tenDecimalRows());
        CHECK(publishNow(p));
        p.close();
    }
    CHECK(scalar(path, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(scalar(path, "SELECT count(*) FROM project WHERE name = 'åäö-v030'") == 1);
    CHECK(scalar(path, "SELECT count(*) FROM pole_before") == 3);
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    checkV030Data(reopened.value());
    auto again = projectdb::polesBefore(reopened.value());
    CHECK(again.ok() && again.value() == tenDecimalRows());
    if (again.ok() && again.value().size() == 3)
        CHECK(again.value()[0].north == "6512240.8500000000");
}

// De sex nycklarna för linberäkningsraderna och vägen tillbaka till lina och skede.
void testLineCalcKeys()
{
    using projectdb::Stage;
    using projectdb::Wire;
    CHECK(projectdb::lineCalcDocKey(Wire::Phase, Stage::Before) == "line_calc_phase_before");
    CHECK(projectdb::lineCalcDocKey(Wire::Phase, Stage::After) == "line_calc_phase_after");
    CHECK(projectdb::lineCalcDocKey(Wire::TopLeft, Stage::Before) == "line_calc_top_left_before");
    CHECK(projectdb::lineCalcDocKey(Wire::TopLeft, Stage::After) == "line_calc_top_left_after");
    CHECK(projectdb::lineCalcDocKey(Wire::TopRight, Stage::Before) == "line_calc_top_right_before");
    CHECK(projectdb::lineCalcDocKey(Wire::TopRight, Stage::After) == "line_calc_top_right_after");
    for (Wire wire : {Wire::Phase, Wire::TopLeft, Wire::TopRight}) {
        for (Stage stage : {Stage::Before, Stage::After}) {
            const auto row = projectdb::lineCalcRowOf(projectdb::lineCalcDocKey(wire, stage));
            CHECK(row.has_value());
            if (row) {
                CHECK(row->first == wire);
                CHECK(row->second == stage);
            }
        }
    }
    CHECK(!projectdb::lineCalcRowOf("ns_calc_phase_before").has_value());
    CHECK(!projectdb::lineCalcRowOf("temp_max").has_value());
    CHECK(!projectdb::lineCalcRowOf("").has_value());
}

// Sparar och läser tillbaka ett T1 med varje fält satt, lindata utan namn och brottlast, och
// utan lindata, och ersätter lastfallen vid en ny sparning.
void testLineCalcRoundTrip()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Linberäkning rundtur", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    projectdb::LineCalc lc = manualCalc(variedInput());
    lc.note = "Anteckning åäö";
    auto id = projectdb::saveLineCalc(p, lc);
    CHECK(id.ok());
    if (!id.ok())
        return;
    CHECK(id.value() > 0);
    const projectdb::LineCalc back = readCalc(p, id.value());
    CHECK(back.id == id.value());
    CHECK(back.note == "Anteckning åäö");
    CHECK(back.docSource.empty());
    CHECK(back.docKeys.empty());
    CHECK(!back.createdUtc.empty());
    CHECK(!back.modifiedUtc.empty());
    checkSameInput(back.input, lc.input);
    CHECK(back.input.conductor && back.input.conductor->id == 0);
    CHECK(back.input.conductor && back.input.conductor->origin == conductor::ConductorOrigin::Own);

    // Lindata utan namn och utan brottlast, och sedan utan lindata alls.
    lc.id = id.value();
    lc.input.conductor->name.clear();
    lc.input.conductor->breakingLoadKn.reset();
    CHECK(projectdb::saveLineCalc(p, lc).ok());
    {
        const projectdb::LineCalc again = readCalc(p, id.value());
        CHECK(again.input.conductor.has_value());
        if (again.input.conductor) {
            CHECK(again.input.conductor->name.empty());
            CHECK(!again.input.conductor->breakingLoadKn.has_value());
        }
        checkSameInput(again.input, lc.input);
        CHECK(again.createdUtc == back.createdUtc);
    }
    lc.input.conductor.reset();
    lc.input.normalSpanM.reset();
    lc.input.tensionMpa.reset();
    CHECK(projectdb::saveLineCalc(p, lc).ok());
    checkSameInput(readCalc(p, id.value()).input, lc.input);

    // Nya lastfall ersätter de gamla: fortfarande 15 rader för beräkningen.
    lc.input.cases[0].name = "Ändrad";
    lc.input.cases[0].manual = linecalc::ManualLoad{1, 2};
    lc.input.cases[3].manual.reset();
    CHECK(projectdb::saveLineCalc(p, lc).ok());
    checkSameInput(readCalc(p, id.value()).input, lc.input);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc_case WHERE calc_id = " + std::to_string(id.value())) == 15);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc") == 1);

    auto all = projectdb::lineCalcs(p);
    CHECK(all.ok() && all.value().size() == 1);
    auto missing = projectdb::lineCalc(p, 9999);
    CHECK(missing.ok() && !missing.value().has_value());
}

// Kopplingen till raderna: ett manuellt värde töms vid koppling, en manuell beräkning kan visas på
// flera rader, en kopplad hör till en rad, och en kopplad som förlorar sin rad blir manuell.
void testLineCalcLinking()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Linberäkning koppling", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    CHECK(projectdb::setDocValue(p, {"line_calc_phase_before", "354", "Excel"}).ok());
    auto m = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::Excel)),
                                     "line_calc_phase_before");
    CHECK(m.ok());
    if (!m.ok())
        return;
    {
        auto values = projectdb::docValues(p);
        CHECK(values.ok() && values.value().size() == 1);
        if (values.ok() && values.value().size() == 1) {
            CHECK(values.value()[0].key == "line_calc_phase_before");
            CHECK(values.value()[0].value.empty());
            CHECK(values.value()[0].reference == "Excel");
        }
    }
    CHECK(projectdb::linkLineCalc(p, m.value(), "line_calc_phase_after").ok());
    CHECK(readCalc(p, m.value()).docKeys.size() == 2);

    // Dokumentationens värden som den kopplade beräkningen K hämtar.
    CHECK(projectdb::setDocConductor(p, projectdb::kTopLeftConductorKey, dotterel()).ok());
    CHECK(projectdb::setDocValue(p, {"tension_top_left", "90", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"normal_span_top_left", "314.6", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_min", "-40", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_max", "60", ""}).ok());

    auto k = projectdb::saveLineCalc(p, linkedCalc("line_calc_top_left_before"));
    CHECK(k.ok());
    if (!k.ok())
        return;
    {
        const projectdb::LineCalc kb = readCalc(p, k.value());
        CHECK(kb.docSource == "line_calc_top_left_before");
        CHECK(kb.docKeys.size() == 1 && kb.docKeys[0] == "line_calc_top_left_before");
    }
    auto bad = projectdb::linkLineCalc(p, k.value(), "line_calc_phase_before");
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    if (!bad.ok())
        CHECK(bad.error().message == "En linberäkning med indata ur Dokumentation hör till en rad.");

    // M på K:s rad gör K manuell, med de värden den hade.
    CHECK(projectdb::linkLineCalc(p, m.value(), "line_calc_top_left_before").ok());
    {
        const projectdb::LineCalc kb = readCalc(p, k.value());
        CHECK(kb.docSource.empty());
        CHECK(kb.docKeys.empty());
        CHECK(kb.input.conductor && kb.input.conductor->name == dotterel().name);
        CHECK(kb.input.normalSpanM == std::optional<double>(314.6));
        CHECK(kb.input.tensionMpa == std::optional<double>(90));
        CHECK(kb.input.minTempC == -40);
        CHECK(kb.input.maxTempC == 60);
        const projectdb::LineCalc mb = readCalc(p, m.value());
        CHECK(mb.docKeys.size() == 3);
    }

    // unlinkDocRow på en rad med en kopplad beräkning gör den manuell.
    auto k2 = projectdb::saveLineCalc(p, linkedCalc("line_calc_top_left_after"));
    CHECK(k2.ok());
    if (k2.ok()) {
        CHECK(projectdb::unlinkDocRow(p, "line_calc_top_left_after").ok());
        const projectdb::LineCalc kb = readCalc(p, k2.value());
        CHECK(kb.docSource.empty());
        CHECK(kb.docKeys.empty());
        CHECK(kb.input.conductor && kb.input.conductor->name == dotterel().name);
        CHECK(kb.input.tensionMpa == std::optional<double>(90));
    }
    // På en rad med en manuell beräkning lämnas den orörd, och raden visar den inte längre.
    const projectdb::LineCalc before = readCalc(p, m.value());
    CHECK(projectdb::unlinkDocRow(p, "line_calc_phase_after").ok());
    const projectdb::LineCalc after = readCalc(p, m.value());
    checkSameInput(after.input, before.input);
    CHECK(after.docSource.empty());
    CHECK(after.docKeys.size() == 2);

    // Okända nycklar och primärnyckeln.
    for (const char* key : {"temp_max", "ns_calc_phase_before"}) {
        auto link = projectdb::linkLineCalc(p, m.value(), key);
        CHECK(!link.ok() && link.error().code == ErrorCode::Invalid);
        auto save = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New)), key);
        CHECK(!save.ok() && save.error().code == ErrorCode::Invalid);
        if (!save.ok())
            CHECK(save.error().message == std::string("Raden ") + key + " kan inte visa en linberäkning.");
    }
    CHECK(countIn(p, "SELECT count(*) FROM line_calc") == 3);
    auto direct = p.local().exec("INSERT INTO doc_line_calc(doc_key, calc_id) VALUES('line_calc_phase_before', " +
                                 std::to_string(k.value()) + ")");
    CHECK(!direct.ok());
}

// Upplösningen av Dokumentationens värden (ren funktion, källor byggda för hand) och
// calculateResolved.
void testLineCalcResolve()
{
    using linecalc::CalcMode;
    using linecalc::LineField;
    using projectdb::LineSourceField;
    const std::string before = "line_calc_phase_before";
    const projectdb::DocLineSources full =
        makeDocs({{"phase_conductor", dotterel().name, ""},
                  {"tension_phase", "90", ""},
                  {"normal_span_phase", "314.6", ""},
                  {"temp_min", "-40", ""},
                  {"temp_max", "60", ""}});

    // Alla fem fälten ur Dokumentation, i läget Excel och i läget Ny.
    for (CalcMode mode : {CalcMode::Excel, CalcMode::New}) {
        linecalc::LineInput base = linecalc::newLineInput(mode);
        base.cases[0].tempSource = linecalc::TempSource::Fixed;
        base.cases[0].tempC = 7;
        const auto r = projectdb::resolveLineInput(base, before, full);
        CHECK(r.issues.empty());
        CHECK(r.input.conductor && r.input.conductor->name == dotterel().name);
        CHECK(r.input.normalSpanM == std::optional<double>(314.6));
        CHECK(r.input.tensionMpa == std::optional<double>(90));
        CHECK(r.input.minTempC == -40);
        CHECK(r.input.maxTempC == 60);
        CHECK(r.sources.size() == 5);
        CHECK(hasSource(r, LineSourceField::Conductor, "phase_conductor"));
        CHECK(hasSource(r, LineSourceField::NormalSpan, "normal_span_phase"));
        CHECK(hasSource(r, LineSourceField::Tension, "tension_phase"));
        CHECK(hasSource(r, LineSourceField::MinTemp, "temp_min"));
        CHECK(hasSource(r, LineSourceField::MaxTemp, "temp_max"));
        // Excel skriver över lastfall 1, 2 och 15 som arkets händelser, Ny följer källorna.
        CHECK(r.input.cases[0].tempC == (mode == CalcMode::Excel ? -40 : 7));
        CHECK(r.input.cases[1].tempC == -20);
        CHECK(r.input.cases[14].tempC == 60);
    }

    // En kopplad normalspannsberäkning går före den gröna raden, och med fel ger den Missing.
    {
        projectdb::DocLineSources docs = full;
        docs.normalSpans = {{"ns_calc_phase_before", 331.7}};
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), before, docs);
        CHECK(r.input.normalSpanM == std::optional<double>(331.7));
        CHECK(hasSource(r, LineSourceField::NormalSpan, "ns_calc_phase_before"));
        docs.normalSpans = {{"ns_calc_phase_before", std::nullopt}};
        const auto bad = projectdb::resolveLineInput(linecalc::newLineInput(), before, docs);
        CHECK(!bad.input.normalSpanM.has_value());
        CHECK(bad.issues.size() == 1);
        const auto* issue = issueFor(bad.issues, LineField::NormalSpan);
        CHECK(issue != nullptr);
        if (issue) {
            CHECK(issue->kind == linecalc::LineIssueKind::Missing);
            CHECK(issue->caseId == 0);
            CHECK(issue->message == "Faslina normalspannsberäkning före ombyggnad har fel och ger "
                                    "inget aₙ. Rätta den i fliken Normalspann.");
        }
    }
    // Ett manuellt värde på normalspannsraden går före den gröna raden.
    {
        projectdb::DocLineSources docs = full;
        docs.values.push_back({"ns_calc_phase_before", "300.5", ""});
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), before, docs);
        CHECK(r.input.normalSpanM == std::optional<double>(300.5));
        CHECK(hasSource(r, LineSourceField::NormalSpan, "ns_calc_phase_before"));
    }
    // Tom linrad, saknad uppspänning och inget aₙ: Missing med texterna i planen.
    {
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), before, makeDocs({}));
        CHECK(!r.input.conductor.has_value());
        CHECK(r.sources.empty());
        const auto* c = issueFor(r.issues, LineField::Conductor);
        const auto* n = issueFor(r.issues, LineField::NormalSpan);
        const auto* t = issueFor(r.issues, LineField::Tension);
        const auto* lo = issueFor(r.issues, LineField::MinTemp);
        const auto* hi = issueFor(r.issues, LineField::MaxTemp);
        CHECK(c && c->message == "Fyll i Faslina i fliken Dokumentation.");
        CHECK(n && n->message == "Fyll i Normalspann faslina eller Faslina normalspannsberäkning före "
                                 "ombyggnad i fliken Dokumentation.");
        CHECK(t && t->message == "Fyll i Uppspänning fas i fliken Dokumentation.");
        CHECK(lo && lo->message == "Fyll i Min temp i fliken Dokumentation.");
        CHECK(hi && hi->message == "Fyll i Max temp i fliken Dokumentation.");
        CHECK(r.issues.size() == 5);
    }
    // En lina som inte finns i projektet.
    {
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), "line_calc_phase_after",
                                                   makeDocs({{"phase_conductor", "Okänd lina", ""}}));
        const auto* c = issueFor(r.issues, LineField::Conductor);
        CHECK(c && c->message == "Linan Okänd lina finns inte i projektet. Välj linan igen i fliken "
                                 "Dokumentation.");
    }
    // "Samma" på Topplina höger: höger-raden löses upp med vänster-värdena.
    {
        const projectdb::DocLineSources docs =
            makeDocs({{"top_conductor_right", "Samma", ""},
                      {"top_conductor_left", dotterel().name, ""},
                      {"tension_top_left", "88", ""},
                      {"normal_span_top_left", "200", ""},
                      {"temp_min", "-40", ""},
                      {"temp_max", "60", ""}});
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), "line_calc_top_right_after", docs);
        CHECK(r.issues.empty());
        CHECK(r.input.conductor && r.input.conductor->name == dotterel().name);
        CHECK(r.input.tensionMpa == std::optional<double>(88));
        CHECK(r.input.normalSpanM == std::optional<double>(200));
        CHECK(hasSource(r, LineSourceField::Tension, "tension_top_left"));
        CHECK(hasSource(r, LineSourceField::NormalSpan, "normal_span_top_left"));
        // Texterna för topplinan med "Samma".
        const auto none = projectdb::resolveLineInput(linecalc::newLineInput(), "line_calc_top_right_after",
                                                      makeDocs({{"top_conductor_right", "Samma", ""}}));
        const auto* c = issueFor(none.issues, LineField::Conductor);
        const auto* n = issueFor(none.issues, LineField::NormalSpan);
        const auto* t = issueFor(none.issues, LineField::Tension);
        CHECK(c && c->message == "Fyll i Topplina vänster i fliken Dokumentation.");
        CHECK(n && n->message == "Fyll i Normalspann topplina eller Topplinor normalspannsberäkning efter "
                                 "ombyggnad i fliken Dokumentation.");
        CHECK(t && t->message == "Fyll i Uppspänning topp i fliken Dokumentation.");
    }
    // Egen topplina höger: texterna för höger.
    {
        const auto r = projectdb::resolveLineInput(
            linecalc::newLineInput(), "line_calc_top_right_before",
            makeDocs({{"top_conductor_right", dotterel().name, ""}}));
        const auto* n = issueFor(r.issues, LineField::NormalSpan);
        const auto* t = issueFor(r.issues, LineField::Tension);
        CHECK(r.input.conductor && r.input.conductor->name == dotterel().name);
        CHECK(n && n->message == "Fyll i Normalspann topplina höger eller Topplina höger normalspannsberäkning "
                                 "före ombyggnad i fliken Dokumentation.");
        CHECK(t && t->message == "Fyll i Uppspänning topp höger i fliken Dokumentation.");
    }
    // Tom docSource ger indata orörd, och en okänd nyckel ger en upplysning.
    {
        const linecalc::LineInput input = variedInput();
        const auto r = projectdb::resolveLineInput(input, "", full);
        CHECK(r.issues.empty());
        CHECK(r.sources.empty());
        checkSameInput(r.input, input);
        const auto unknown = projectdb::resolveLineInput(input, "temp_max", full);
        CHECK(unknown.issues.size() == 1);
        if (unknown.issues.size() == 1) {
            CHECK(unknown.issues[0].field == LineField::None);
            CHECK(unknown.issues[0].message == "Raden temp_max finns inte i Dokumentation.");
        }
        checkSameInput(unknown.input, input);
    }
    // Utan min respektive max: Missing, och inget resultat fast calculateLine kunde räkna.
    {
        projectdb::DocLineSources noMin = full;
        noMin.values.erase(std::remove_if(noMin.values.begin(), noMin.values.end(),
                                          [](const projectdb::DocValue& v) { return v.key == "temp_min"; }),
                           noMin.values.end());
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), before, noMin);
        CHECK(r.issues.size() == 1);
        const auto* issue = issueFor(r.issues, LineField::MinTemp);
        CHECK(issue && issue->message == "Fyll i Min temp i fliken Dokumentation.");
        CHECK(r.input.minTempC == -50);
        CHECK(linecalc::calculateLine(r.input).result.has_value());
        CHECK(!projectdb::calculateResolved(r).result.has_value());

        projectdb::DocLineSources noMax = full;
        noMax.values.erase(std::remove_if(noMax.values.begin(), noMax.values.end(),
                                          [](const projectdb::DocValue& v) { return v.key == "temp_max"; }),
                           noMax.values.end());
        const auto r2 = projectdb::resolveLineInput(linecalc::newLineInput(), before, noMax);
        const auto* issue2 = issueFor(r2.issues, LineField::MaxTemp);
        CHECK(issue2 && issue2->message == "Fyll i Max temp i fliken Dokumentation.");
        CHECK(linecalc::calculateLine(r2.input).result.has_value());
        CHECK(!projectdb::calculateResolved(r2).result.has_value());
    }
    // calculateResolved: upplösningens upplysning står först och beräkningens Missing för
    // samma fält tas bort. Utan upplysningar blir det samma resultat som calculateLine.
    {
        projectdb::DocLineSources noTension = full;
        noTension.values.erase(
            std::remove_if(noTension.values.begin(), noTension.values.end(),
                           [](const projectdb::DocValue& v) { return v.key == "tension_phase"; }),
            noTension.values.end());
        const auto r = projectdb::resolveLineInput(linecalc::newLineInput(), before, noTension);
        const auto own = linecalc::calculateLine(r.input);
        CHECK(issueFor(own.issues, LineField::Tension) != nullptr);
        const auto calc = projectdb::calculateResolved(r);
        CHECK(!calc.result.has_value());
        CHECK(!calc.issues.empty());
        if (!calc.issues.empty())
            CHECK(calc.issues[0].message == "Fyll i Uppspänning fas i fliken Dokumentation.");
        CHECK(issueFor(calc.issues, LineField::Tension) != nullptr);
        std::size_t tensionIssues = 0;
        for (const auto& issue : calc.issues)
            if (issue.field == LineField::Tension)
                ++tensionIssues;
        CHECK(tensionIssues == 1);

        const projectdb::DocLineSources t1Docs =
            makeDocs({{"phase_conductor", dotterel().name, ""},
                      {"tension_phase", "90", ""},
                      {"normal_span_phase", "314.6", ""},
                      {"temp_min", "-50", ""},
                      {"temp_max", "50", ""}});
        const auto ok = projectdb::resolveLineInput(linecalc::newLineInput(), before, t1Docs);
        CHECK(ok.issues.empty());
        const auto good = projectdb::calculateResolved(ok);
        const auto direct = linecalc::calculateLine(t1Input(CalcMode::New));
        CHECK(good.result.has_value() && direct.result.has_value());
        if (good.result && direct.result) {
            CHECK(relClose(good.result->stakingMall, direct.result->stakingMall, 1e-12));
            CHECK(relClose(good.result->stakingMall, 353.71610854541211, 1e-5));   // läget New, exakt pi
        }
        CHECK(good.issues.size() == direct.issues.size());
    }
}

// detachLineCalc skriver Dokumentationens värden som beräkningens egna, och en kopplad beräkning
// lagras utan lina, aₙ och σ₀.
void testLineCalcDetach()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Linberäkning detach", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, dotterel()).ok());
    CHECK(projectdb::setDocValue(p, {"tension_phase", "90", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"normal_span_phase", "314.6", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_min", "-40", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_max", "60", ""}).ok());

    // Sparas med lindata, aₙ och σ₀ i indata, men lagras utan dem.
    projectdb::LineCalc lc = linkedCalc("line_calc_phase_before");
    lc.input = t1Input(linecalc::CalcMode::New);
    lc.input.normalSpanM = 100;
    lc.input.tensionMpa = 50;
    auto id = projectdb::saveLineCalc(p, lc);
    CHECK(id.ok());
    if (!id.ok())
        return;
    const std::string sel = "SELECT count(*) FROM line_calc WHERE id = " + std::to_string(id.value());
    CHECK(countIn(p, sel + " AND cond_name IS NULL AND normal_span_m IS NULL AND tension_mpa IS NULL") == 1);
    CHECK(countIn(p, sel + " AND cond_type = '' AND cond_area_mm2 IS NULL AND doc_source IS NOT NULL") == 1);
    {
        const projectdb::LineCalc back = readCalc(p, id.value());
        CHECK(back.docSource == "line_calc_phase_before");
        CHECK(!back.input.conductor.has_value());
        CHECK(!back.input.normalSpanM.has_value());
        CHECK(!back.input.tensionMpa.has_value());
    }

    // En ändring i Dokumentation syns i nästa upplösning.
    auto sources = projectdb::docLineSources(p);
    CHECK(sources.ok());
    if (!sources.ok())
        return;
    CHECK(projectdb::resolveLineInput(readCalc(p, id.value()).input, "line_calc_phase_before",
                                      sources.value()).input.tensionMpa == std::optional<double>(90));
    CHECK(projectdb::setDocValue(p, {"tension_phase", "95", ""}).ok());
    sources = projectdb::docLineSources(p);
    CHECK(sources.ok());
    if (!sources.ok())
        return;
    CHECK(projectdb::resolveLineInput(readCalc(p, id.value()).input, "line_calc_phase_before",
                                      sources.value()).input.tensionMpa == std::optional<double>(95));

    // Detach skriver värdena som egna, och kopplingen till raden står kvar.
    CHECK(projectdb::detachLineCalc(p, id.value()).ok());
    {
        const projectdb::LineCalc back = readCalc(p, id.value());
        CHECK(back.docSource.empty());
        CHECK(back.docKeys.size() == 1 && back.docKeys[0] == "line_calc_phase_before");
        CHECK(back.input.conductor && back.input.conductor->name == dotterel().name);
        CHECK(back.input.normalSpanM == std::optional<double>(314.6));
        CHECK(back.input.tensionMpa == std::optional<double>(95));
        CHECK(back.input.minTempC == -40);
        CHECK(back.input.maxTempC == 60);
    }
    // Ändras Dokumentation efteråt ändras inte beräkningen. En manuell lämnas orörd.
    CHECK(projectdb::setDocValue(p, {"tension_phase", "100", ""}).ok());
    CHECK(readCalc(p, id.value()).input.tensionMpa == std::optional<double>(95));
    CHECK(projectdb::detachLineCalc(p, id.value()).ok());
    CHECK(readCalc(p, id.value()).input.tensionMpa == std::optional<double>(95));
    auto missing = projectdb::detachLineCalc(p, 9999);
    CHECK(!missing.ok() && missing.error().code == ErrorCode::NotFound);
}

// Ta bort en linberäkning med två rader: lastfall och kopplingar följer med, och ett id som
// saknas är inget fel.
void testLineCalcRemove()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Linberäkning ta bort", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    auto id = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::Excel)),
                                      "line_calc_phase_before");
    CHECK(id.ok());
    if (!id.ok())
        return;
    CHECK(projectdb::linkLineCalc(p, id.value(), "line_calc_phase_after").ok());
    CHECK(projectdb::setDocValue(p, {"temp_max", "50", ""}).ok());
    CHECK(countIn(p, "SELECT count(*) FROM doc_line_calc") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc_case") == 15);

    CHECK(projectdb::removeLineCalc(p, id.value()).ok());
    CHECK(countIn(p, "SELECT count(*) FROM line_calc") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc_case") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM doc_line_calc") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM doc_value") == 1);
    CHECK(projectdb::removeLineCalc(p, 9999).ok());
}

// ---- Rådata från importen av en stolptabell ----

using poletable::ImportCell;
using poletable::ImportCellKind;
using poletable::ImportColumn;
using poletable::ImportRecord;
using poletable::ImportRow;

// Texten i första kolumnen på första raden i en SQL-fråga mot arbetskopian, "" utan rad.
std::string textIn(projectdb::ProjectDb& p, const std::string& sql)
{
    auto stmt = p.local().prepare(sql);
    CHECK(stmt.ok());
    if (!stmt.ok())
        return {};
    auto row = stmt.value().step();
    CHECK(row.ok());
    return row.ok() && row.value() ? stmt.value().text(0) : std::string{};
}

// En importpost till tenDecimalRows(): tre rader (Excelrad 19, 20 och 22), alla fyra cellslag, en
// text med radbrytning, ett tal med 17 siffror och kolumner med och utan fält.
ImportRecord sampleRecord(const std::vector<poletable::PoleRow>& rows)
{
    const std::string nl(1, char{10});
    ImportRecord rec;
    rec.fileName = "Stolptabell åäö.xlsm";
    rec.sheetName = "Stolptabell";
    rec.title = "Stolptabell i Banken Ver. 6 GRUNDLÄGGNING & JORDNING";
    rec.version = "Ver. 6";
    rec.headerFirstRow = 11;
    rec.headerLastRow = 15;
    rec.firstDataRow = 19;
    rec.fromPole = rows.front().pole;
    rec.toPole = rows.back().pole;
    rec.columns = {{1, "A", "Internt Id", -1},
                   {2, "B", "Objekt ID", -1},
                   {9, "I", "Koordinater › N › SWEREF 99 TM", poletable::kNorth},
                   {18, "R", "Profil › Stpl nr › Slutgiltigt", poletable::kPole},
                   {23, "W", "Profil › Av › Max temp › m", poletable::kAv},
                   {25, "Y", "", -1},
                   {60, "BH", "Stag › E › cm", -1}};
    rec.rows.resize(3);
    rec.rows[0] = {19, rows[0].pole,
                   {{1, ImportCellKind::Number, "214021"},
                    {2, ImportCellKind::Text, "L1:0001"},
                    {9, ImportCellKind::Number, "6512240.85"},
                    {18, ImportCellKind::Text, rows[0].pole},
                    {23, ImportCellKind::Number, "422.10000000000002"}}};
    rec.rows[1] = {20, rows[1].pole,
                   {{2, ImportCellKind::Text, "L1:0002"},
                    {18, ImportCellKind::Text, rows[1].pole},
                    {60, ImportCellKind::Text, "256" + nl + "256"}}};
    rec.rows[2] = {22, rows[2].pole,
                   {{18, ImportCellKind::Text, rows[2].pole},
                    {23, ImportCellKind::Bool, "1"},
                    {25, ImportCellKind::Error, "#N/A"}}};
    return rec;
}

// Posten som lastPoleImport ska ge: samma post med tidpunkten som projektet satte.
ImportRecord withStamp(ImportRecord rec, const std::string& stamp)
{
    rec.importedUtc = stamp;
    return rec;
}

// Importen skriver raderna och rådata, och lastPoleImport ger samma post tillbaka (också efter
// publicering och ny öppning). SQL-frågan i planen ger rätt celler per stolpe.
void testPoleImportRoundTrip()
{
    const std::string path = join(g_share, "Import rådata.kalkyl");
    const std::vector<poletable::PoleRow> rows = tenDecimalRows();
    const ImportRecord rec = sampleRecord(rows);
    std::string stamp;
    {
        auto created = projectdb::ProjectDb::create(path, "Import rådata", options());
        CHECK(created.ok());
        if (!created.ok())
            return;
        projectdb::ProjectDb& p = created.value();
        auto none = projectdb::lastPoleImport(p);
        CHECK(none.ok() && !none.value().has_value());

        CHECK(projectdb::importPolesBefore(p, rows, rec).ok());
        auto got = projectdb::lastPoleImport(p);
        CHECK(got.ok() && got.value().has_value());
        if (!got.ok() || !got.value())
            return;
        stamp = got.value()->importedUtc;
        CHECK(!stamp.empty());
        CHECK(*got.value() == withStamp(rec, stamp));
        auto before = projectdb::polesBefore(p);
        CHECK(before.ok() && before.value() == rows);

        // Slagen och fältnamnen som de lagras.
        CHECK(countIn(p, "SELECT count(*) FROM pole_import") == 1);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_column") == 7);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_row") == 3);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell") == 11);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell WHERE kind = 'number'") == 3);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell WHERE kind = 'text'") == 6);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell WHERE kind = 'bool' AND text = '1'") == 1);
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell WHERE kind = 'error' AND text = '#N/A'") == 1);
        CHECK(textIn(p, "SELECT field FROM pole_import_column WHERE col = 9") == "coord_n");
        CHECK(textIn(p, "SELECT field FROM pole_import_column WHERE col = 18") == "pole");
        CHECK(countIn(p, "SELECT count(*) FROM pole_import_column WHERE field IS NULL") == 4);
        CHECK(textIn(p, "SELECT text FROM pole_import_cell WHERE excel_row = 19 AND col = 23") ==
              "422.10000000000002");
        CHECK(textIn(p, "SELECT file_name FROM pole_import") == "Stolptabell åäö.xlsm");
        CHECK(textIn(p, "SELECT position FROM pole_import_row WHERE excel_row = 22") == "2");

        // Exemplet i planen 6.3: alla celler på en stolpe, i kolumnordning.
        auto stmt = p.local().prepare(R"sql(
SELECT c.letter, c.header, x.text
FROM pole_import_row r
JOIN pole_import_cell x ON x.excel_row = r.excel_row
JOIN pole_import_column c ON c.col = x.col
WHERE r.pole = 'Åkerö-ÄÖ'
ORDER BY x.col
)sql");
        CHECK(stmt.ok());
        if (stmt.ok()) {
            std::vector<std::string> letters;
            std::vector<std::string> texts;
            while (true) {
                auto step = stmt.value().step();
                CHECK(step.ok());
                if (!step.ok() || !step.value())
                    break;
                letters.push_back(stmt.value().text(0));
                texts.push_back(stmt.value().text(2));
            }
            CHECK((letters == std::vector<std::string>{"B", "R", "BH"}));
            CHECK(texts.size() == 3 && texts[0] == "L1:0002" && texts[1] == "Åkerö-ÄÖ" &&
                  texts[2] == "256" + std::string(1, char{10}) + "256");
        }
        CHECK(publishNow(p));
        p.close();
    }
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    auto got = projectdb::lastPoleImport(reopened.value());
    CHECK(got.ok() && got.value().has_value() && *got.value() == withStamp(rec, stamp));
}

// En andra import ersätter allt i de fyra tabellerna, och inga celler från den första finns kvar.
void testPoleImportReplaced()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Import ersatt.kalkyl"), "Import ersatt", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    const std::vector<poletable::PoleRow> first = tenDecimalRows();
    CHECK(projectdb::importPolesBefore(p, first, sampleRecord(first)).ok());

    const std::vector<poletable::PoleRow> second = {annexRows()[2], annexRows()[3]};
    ImportRecord rec;
    rec.fileName = "Andra.xlsx";
    rec.sheetName = "Blad";
    rec.headerFirstRow = 1;
    rec.headerLastRow = 1;
    rec.firstDataRow = 5;
    rec.fromPole = "ST0102";
    rec.toPole = "ST0103";
    rec.columns = {{2, "B", "Stolpnr", poletable::kPole}, {3, "C", "N", poletable::kNorth}};
    rec.rows = {{5, "ST0102", {{2, ImportCellKind::Text, "ST0102"}, {3, ImportCellKind::Number, "6511380"}}},
                {6, "ST0103", {{2, ImportCellKind::Text, "ST0103"}}}};
    CHECK(projectdb::importPolesBefore(p, second, rec).ok());

    CHECK(countIn(p, "SELECT count(*) FROM pole_import") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pole_import_column") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM pole_import_row") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell") == 3);
    CHECK(countIn(p, "SELECT count(*) FROM pole_import_row WHERE excel_row IN (19, 20, 22)") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM pole_import_cell WHERE col NOT IN (2, 3)") == 0);
    CHECK(textIn(p, "SELECT file_name FROM pole_import") == "Andra.xlsx");
    auto got = projectdb::lastPoleImport(p);
    CHECK(got.ok() && got.value().has_value());
    if (got.ok() && got.value())
        CHECK(*got.value() == withStamp(rec, got.value()->importedUtc));
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value() == second);
}

// Handändringar rör inte rådata: setPoles (båda skedena), copyBeforeToAfter, setAutoSettings och
// en tömd Stolptabell före lämnar posten lika.
void testPoleImportUntouched()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Import orörd.kalkyl"), "Import orörd", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    const std::vector<poletable::PoleRow> rows = tenDecimalRows();
    CHECK(projectdb::importPolesBefore(p, rows, sampleRecord(rows)).ok());
    auto saved = projectdb::lastPoleImport(p);
    CHECK(saved.ok() && saved.value().has_value());
    if (!saved.ok() || !saved.value())
        return;
    const ImportRecord expected = *saved.value();

    const auto unchanged = [&]() {
        auto now = projectdb::lastPoleImport(p);
        CHECK(now.ok() && now.value().has_value() && *now.value() == expected);
    };
    std::vector<poletable::PoleRow> changed = annexRows();
    CHECK(projectdb::setPoles(p, Stage::Before, changed).ok());
    unchanged();
    changed[0].north = "1";
    CHECK(projectdb::setPoles(p, Stage::Before, changed).ok());
    unchanged();
    CHECK(projectdb::setPoles(p, Stage::After, annexRows()).ok());
    unchanged();
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
    unchanged();
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    unchanged();
    CHECK(projectdb::setPoles(p, Stage::Before, {}).ok());
    unchanged();
}

// Poster som inte hänger ihop ger Invalid, och inget ändras: raderna, rådata och revisionen.
void testPoleImportInvalid()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Import ogiltig.kalkyl"), "Import ogiltig", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    const std::vector<poletable::PoleRow> rows = tenDecimalRows();
    const ImportRecord rec = sampleRecord(rows);
    CHECK(projectdb::importPolesBefore(p, rows, rec).ok());
    auto saved = projectdb::lastPoleImport(p);
    CHECK(saved.ok() && saved.value().has_value());
    if (!saved.ok() || !saved.value())
        return;
    const ImportRecord expected = *saved.value();
    const std::uint64_t revision = p.revision();
    const std::string incomplete = "Importen av stolptabellen är ofullständig och sparades inte.";

    // Ett fel i posten: Invalid med den fasta texten och en detalj.
    const auto expectIncomplete = [&](const std::vector<poletable::PoleRow>& r, const ImportRecord& bad) {
        auto result = projectdb::importPolesBefore(p, r, bad);
        CHECK(!result.ok());
        if (result.ok())
            return;
        CHECK(result.error().code == ErrorCode::Invalid);
        CHECK(result.error().message == incomplete);
        CHECK(!result.error().detail.empty());
    };

    ImportRecord fewer = rec;
    fewer.rows.pop_back();
    expectIncomplete(rows, fewer);

    ImportRecord wrongPole = rec;
    wrongPole.rows[1].pole = "Annan";
    expectIncomplete(rows, wrongPole);

    std::vector<poletable::PoleRow> withEmpty = rows;
    withEmpty[1] = poletable::PoleRow{};
    ImportRecord emptyRec = rec;
    emptyRec.rows[1].pole = "";
    expectIncomplete(withEmpty, emptyRec);

    ImportRecord sameField = rec;
    sameField.columns[0].field = poletable::kPole;
    expectIncomplete(rows, sameField);

    ImportRecord sameColumn = rec;
    sameColumn.columns[1].column = sameColumn.columns[0].column;
    expectIncomplete(rows, sameColumn);

    ImportRecord unknownColumn = rec;
    unknownColumn.rows[0].cells.push_back({99, ImportCellKind::Text, "x"});
    expectIncomplete(rows, unknownColumn);

    ImportRecord sameRow = rec;
    sameRow.rows[1].excelRow = sameRow.rows[0].excelRow;
    expectIncomplete(rows, sameRow);

    // Ett ogiltigt tal ger texten som setPoles ger.
    std::vector<poletable::PoleRow> badNumber = rows;
    badNumber[0].north = "6512240,85";
    auto invalid = projectdb::importPolesBefore(p, badNumber, rec);
    CHECK(!invalid.ok());
    if (!invalid.ok()) {
        CHECK(invalid.error().code == ErrorCode::Invalid);
        CHECK(invalid.error().message == "Stolptabell före har ett ogiltigt tal på rad 1 i kolumnen Koordinat N.");
    }

    auto now = projectdb::lastPoleImport(p);
    CHECK(now.ok() && now.value().has_value() && *now.value() == expected);
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value() == rows);
    CHECK(p.revision() == revision);
}

// Ett skrivskyddat projekt ger AccessDenied för alla skrivningar och förblir oförändrat.
void testReadOnlyWrites()
{
    const std::string path = join(g_share, "Skrivskyddat.kalkyl");
    {
        auto created = projectdb::ProjectDb::create(path, "Skrivskyddat", options());
        CHECK(created.ok());
        if (!created.ok())
            return;
        projectdb::NormalSpan ns;
        ns.poles = exampleC();
        CHECK(projectdb::saveNormalSpan(created.value(), ns).ok());
        CHECK(projectdb::saveLineCalc(created.value(), manualCalc(t1Input(linecalc::CalcMode::New))).ok());
        CHECK(publishNow(created.value()));
    }
    auto opened = projectdb::ProjectDb::open(path, options(projectdb::Access::ReadOnly));
    CHECK(opened.ok());
    if (!opened.ok())
        return;
    projectdb::ProjectDb& p = opened.value();
    projectdb::NormalSpan ns;
    ns.poles = exampleC();
    CHECK(projectdb::setDocValue(p, {"temp_max", "1", ""}).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, curlew()).error().code ==
          ErrorCode::AccessDenied);
    CHECK(projectdb::refreshProjectConductor(p, curlew()).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::saveNormalSpan(p, ns).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::linkNormalSpan(p, 1, "ns_calc_phase_before").error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::unlinkDocRow(p, "ns_calc_phase_before").error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::removeNormalSpan(p, 1).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New))).error().code ==
          ErrorCode::AccessDenied);
    CHECK(projectdb::linkLineCalc(p, 1, "line_calc_phase_before").error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::detachLineCalc(p, 1).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::removeLineCalc(p, 1).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::setPolesBefore(p, tenDecimalRows()).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::setPoles(p, projectdb::Stage::After, tenDecimalRows()).error().code ==
          ErrorCode::AccessDenied);
    CHECK(projectdb::setAutoSettings(p, projectdb::Stage::Before, {}).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::copyBeforeToAfter(p).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::importPolesBefore(p, tenDecimalRows(), sampleRecord(tenDecimalRows())).error().code ==
          ErrorCode::AccessDenied);
    CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(1, 2), lineheight::Part::Outer, "12.3").error().code ==
          ErrorCode::AccessDenied);
    CHECK(projectdb::setTopAv(p, 1, "265.9").error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::setClashSettings(p, clashcalc::StoredSettings{}).error().code == ErrorCode::AccessDenied);
    clashcalc::StoredPole clashPole;
    clashPole.rowId = 1;
    clashPole.poleType = "Portal";
    CHECK(projectdb::setClashPole(p, clashPole).error().code == ErrorCode::AccessDenied);
    CHECK(!p.isModified());
    CHECK(p.revision() == 0);
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && spans.value().size() == 1);
    auto calcs = projectdb::lineCalcs(p);
    CHECK(calcs.ok() && calcs.value().size() == 1);
    auto poles = projectdb::polesBefore(p);
    CHECK(poles.ok() && poles.value().empty());
}

// De lagrade automatiska beräkningarna går att läsa i ett skrivskyddat projekt, och de tre
// skrivningarna för automatiskt läge ger AccessDenied utan att något ändras.
void testReadOnlyAutoCalcs()
{
    const std::string path = join(g_share, "Skrivskyddat automatiskt.kalkyl");
    {
        auto created = projectdb::ProjectDb::create(path, "Skrivskyddat automatiskt", options());
        CHECK(created.ok());
        if (!created.ok())
            return;
        projectdb::ProjectDb& w = created.value();
        CHECK(projectdb::setPoles(w, projectdb::Stage::Before, annexRows()).ok());
        CHECK(projectdb::setAutoSettings(w, projectdb::Stage::Before, standardSettings()).ok());
        CHECK(publishNow(w));
    }
    auto opened = projectdb::ProjectDb::open(path, options(projectdb::Access::ReadOnly));
    CHECK(opened.ok());
    if (!opened.ok())
        return;
    projectdb::ProjectDb& p = opened.value();
    auto spans = projectdb::normalSpans(p);
    CHECK(spans.ok() && spans.value().size() == 2);
    if (spans.ok() && spans.value().size() == 2) {
        CHECK(spans.value()[0].automatic.has_value() && spans.value()[1].automatic.has_value());
        CHECK(spans.value()[0].poles.size() == 6);
    }
    auto calcs = projectdb::lineCalcs(p);
    CHECK(calcs.ok() && calcs.value().size() == 2);
    auto settings = projectdb::autoSettings(p, projectdb::Stage::Before);
    CHECK(settings.ok() && settings.value() == standardSettings());
    CHECK(projectdb::setAutoSettings(p, projectdb::Stage::Before, {}).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::setPoles(p, projectdb::Stage::After, annexRows()).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::copyBeforeToAfter(p).error().code == ErrorCode::AccessDenied);
    CHECK(p.revision() == 0);
    auto again = projectdb::normalSpans(p);
    CHECK(again.ok() && again.value().size() == 2);
}

// Ogiltiga gränser och tal ger Invalid, och ett id som saknas ger NotFound.
void testInvalid()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Ogiltigt.kalkyl"), "Ogiltigt", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    const double nan = std::numeric_limits<double>::quiet_NaN();

    projectdb::NormalSpan ns;
    ns.poles = exampleC();
    ns.limits.longest = 0;
    CHECK(projectdb::saveNormalSpan(p, ns).error().code == ErrorCode::Invalid);
    ns.limits.longest = nan;
    CHECK(projectdb::saveNormalSpan(p, ns).error().code == ErrorCode::Invalid);
    ns.limits = {};
    ns.limits.localMax = -1;
    CHECK(projectdb::saveNormalSpan(p, ns).error().code == ErrorCode::Invalid);
    ns.limits = {};
    ns.poles[1].lengthM = nan;
    CHECK(projectdb::saveNormalSpan(p, ns).error().code == ErrorCode::Invalid);
    ns.poles = exampleC();
    CHECK(countIn(p, "SELECT count(*) FROM normal_span") == 0);
    CHECK(!p.isModified());

    ns.id = 9999;
    CHECK(projectdb::saveNormalSpan(p, ns).error().code == ErrorCode::NotFound);
    CHECK(projectdb::linkNormalSpan(p, 9999, "ns_calc_phase_before").error().code == ErrorCode::NotFound);
    CHECK(!p.isModified());

    // Linberäkningar: tal som inte är ändliga, olika nycklar och id som saknas.
    const std::string invalidNumber = "Ogiltigt tal.";
    projectdb::LineCalc lc = manualCalc(t1Input(linecalc::CalcMode::New));
    lc.input.cases[4].windMagnitudePercent = nan;
    auto bad = projectdb::saveLineCalc(p, lc);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    if (!bad.ok())
        CHECK(bad.error().message == invalidNumber);
    lc = manualCalc(t1Input(linecalc::CalcMode::New));
    lc.input.conductor->weightNPerM = nan;
    bad = projectdb::saveLineCalc(p, lc);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    lc = manualCalc(t1Input(linecalc::CalcMode::New));
    lc.input.constants.gravity = nan;
    bad = projectdb::saveLineCalc(p, lc);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    lc = manualCalc(t1Input(linecalc::CalcMode::New));
    lc.input.cases[2].manual = linecalc::ManualLoad{nan, 1};
    bad = projectdb::saveLineCalc(p, lc);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    lc = manualCalc(t1Input(linecalc::CalcMode::New));
    lc.docSource = "line_calc_phase_before";
    bad = projectdb::saveLineCalc(p, lc, "line_calc_phase_after");
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    if (!bad.ok())
        CHECK(bad.error().message == "En linberäkning med indata ur Dokumentation hör till en rad.");
    lc = manualCalc(t1Input(linecalc::CalcMode::New));
    lc.id = 9999;
    bad = projectdb::saveLineCalc(p, lc);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::NotFound);
    if (!bad.ok())
        CHECK(bad.error().message == "Linberäkningen finns inte längre i projektet.");
    CHECK(projectdb::linkLineCalc(p, 9999, "line_calc_phase_before").error().code == ErrorCode::NotFound);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc") == 0);
    CHECK(!p.isModified());

    // En okänd text i en lagrad kolumn ger Invalid vid läsning.
    auto id = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New)));
    CHECK(id.ok());
    if (!id.ok())
        return;
    const std::string where = " WHERE id = " + std::to_string(id.value());
    CHECK(p.local().exec("UPDATE line_calc SET mode = 'okänt'" + where).ok());
    auto read = projectdb::lineCalc(p, id.value());
    CHECK(!read.ok() && read.error().code == ErrorCode::Invalid);
    if (!read.ok())
        CHECK(read.error().message == "Linberäkningen " + std::to_string(id.value()) +
                                          " i projektfilen är skadad.");
    CHECK(p.local().exec("UPDATE line_calc SET mode = 'new'" + where).ok());
    CHECK(projectdb::lineCalc(p, id.value()).ok());
    CHECK(p.local().exec("UPDATE line_calc_case SET temp_source = 'okänt' WHERE case_id = 3").ok());
    CHECK(!projectdb::lineCalc(p, id.value()).ok());
    CHECK(p.local().exec("UPDATE line_calc_case SET temp_source = 'fixed' WHERE case_id = 3").ok());
    CHECK(p.local().exec("UPDATE line_calc_case SET pressure_source = 'okänt' WHERE case_id = 4").ok());
    CHECK(!projectdb::lineCalc(p, id.value()).ok());
    CHECK(p.local().exec("UPDATE line_calc_case SET pressure_source = 'fixed' WHERE case_id = 4").ok());
    CHECK(p.local().exec("DELETE FROM line_calc_case WHERE case_id = 15").ok());
    CHECK(!projectdb::lineCalc(p, id.value()).ok());
}

// Ett tal som inte är kanonisk decimaltext ger Invalid med rad och kolumn, och ingenting ändras.
void testPoleTableInvalid()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Ogiltig stolptabell", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setPolesBefore(p, tenDecimalRows()).ok());
    const auto revision = p.revision();

    // Decimalkomma är inte kanonisk text, och bokstäver är inget tal. Raden räknas från 1.
    std::vector<poletable::PoleRow> rows = tenDecimalRows();
    rows[1].av = "6512240,85";
    auto bad = projectdb::setPolesBefore(p, rows);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    if (!bad.ok())
        CHECK(bad.error().message == "Stolptabell före har ett ogiltigt tal på rad 2 i kolumnen Av.");

    rows = tenDecimalRows();
    rows[2].north = "abc";
    bad = projectdb::setPolesBefore(p, rows);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    if (!bad.ok())
        CHECK(bad.error().message == "Stolptabell före har ett ogiltigt tal på rad 3 i kolumnen Koordinat N.");

    // En ogiltig rad som står sist bland tomma rader avvisas också, och inget har ändrats.
    rows = tenDecimalRows();
    rows.push_back(poleRow("", "", "", "", "", "", "1e5", ""));
    bad = projectdb::setPolesBefore(p, rows);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    CHECK(p.revision() == revision);
    auto back = projectdb::polesBefore(p);
    CHECK(back.ok() && back.value() == tenDecimalRows());

    // Samma fel för Stolptabell efter, med den tabellens namn, och före är orört.
    rows = tenDecimalRows();
    rows[1].ah = "x";
    bad = projectdb::setPoles(p, projectdb::Stage::After, rows);
    CHECK(!bad.ok() && bad.error().code == ErrorCode::Invalid);
    if (!bad.ok())
        CHECK(bad.error().message == "Stolptabell efter har ett ogiltigt tal på rad 2 i kolumnen Ah.");
    CHECK(p.revision() == revision);
    auto after = projectdb::poles(p, projectdb::Stage::After);
    CHECK(after.ok() && after.value().empty());
}

// Revisionen räknas upp av varje skrivning, och en skrivning efter bilden lämnar projektet ändrat.
void testRevision()
{
    auto created = projectdb::ProjectDb::create(join(g_share, "Revision.kalkyl"), "Revision", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    CHECK(p.revision() == 0);
    CHECK(projectdb::setDocValue(p, {"temp_max", "40", ""}).ok());
    CHECK(p.revision() == 1);
    auto snap = p.snapshot();
    CHECK(snap.ok());
    if (!snap.ok())
        return;
    CHECK(snap.value().revision == 1);
    CHECK(projectdb::setDocValue(p, {"temp_max", "41", ""}).ok());
    CHECK(p.revision() == 2);
    auto stamp = projectdb::ProjectDb::publish(snap.value(), std::stop_token{});
    CHECK(stamp.ok());
    if (!stamp.ok())
        return;
    p.published(snap.value(), stamp.value());
    CHECK(p.isModified());
    CHECK(publishNow(p));
    CHECK(!p.isModified());
    CHECK(projectdb::setPolesBefore(p, tenDecimalRows()).ok());
    CHECK(p.revision() == 3);
    CHECK(p.isModified());

    // De tre skrivningarna för automatiskt läge räknar upp revisionen ett steg var, och synkningen
    // i dem ger ingen extra uppräkning.
    CHECK(projectdb::setAutoSettings(p, projectdb::Stage::Before, standardSettings()).ok());
    CHECK(p.revision() == 4);
    CHECK(projectdb::setPoles(p, projectdb::Stage::After, annexRows()).ok());
    CHECK(p.revision() == 5);
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    CHECK(p.revision() == 6);

    // Linhöjderna är skrivningar med en uppräkning var. En vägrad skrivning räknar inte upp.
    CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(1, 2), lineheight::Part::Outer, "12.3").ok());
    CHECK(p.revision() == 7);
    CHECK(projectdb::setTopAv(p, 2, "265.9").ok());
    CHECK(p.revision() == 8);
    CHECK(!projectdb::setSpanHeight(p, lineheight::spanKey(1, 3), lineheight::Part::Outer, "1").ok());
    CHECK(p.revision() == 8);

    // Importen av en stolptabell är en skrivning, med synkningen i samma transaktion.
    CHECK(projectdb::importPolesBefore(p, tenDecimalRows(), sampleRecord(tenDecimalRows())).ok());
    CHECK(p.revision() == 9);

    // Sammanslagningens indata är skrivningar med en uppräkning var. En vägrad skrivning räknar inte upp.
    CHECK(projectdb::setClashSettings(p, fullClashSettings()).ok());
    CHECK(p.revision() == 10);
    CHECK(projectdb::setClashPole(p, fullClashPole(1)).ok());
    CHECK(p.revision() == 11);
    CHECK(!projectdb::setClashPole(p, fullClashPole(99)).ok());
    CHECK(p.revision() == 11);
}

// ---- Radernas id och linhöjderna ----

// Tolv stolpar ST0374–ST0385 med Av, Av Fas2, Av Fas3 och H, utan id.
std::vector<poletable::PoleRow> twelveRows()
{
    std::vector<poletable::PoleRow> rows;
    for (int i = 0; i < 12; ++i) {
        poletable::PoleRow row = poleRow(("ST0" + std::to_string(374 + i)).c_str(), "300", "", "", "", "", "140", "");
        row.av2 = "300";
        row.av3 = "300";
        rows.push_back(row);
    }
    return rows;
}

// Linhöjderna som de ligger i projektet.
lineheight::StoredHeights storedOf(projectdb::ProjectDb& p)
{
    auto s = projectdb::lineHeights(p);
    CHECK(s.ok());
    return s.ok() ? s.value() : lineheight::StoredHeights{};
}

// Sant när spannet finns med exakt de tre värdena.
bool hasSpan(const lineheight::StoredHeights& s, std::int64_t a, std::int64_t b, const std::string& outer,
             const std::string& middle, const std::string& top)
{
    const auto it = s.spans.find(lineheight::spanKey(a, b));
    return it != s.spans.end() && it->second == lineheight::SpanHeights{outer, middle, top};
}

// Raderna i Stolptabell efter med sina id, eller en tom lista.
std::vector<poletable::PoleRow> afterRows(projectdb::ProjectDb& p)
{
    auto rows = projectdb::poles(p, Stage::After);
    CHECK(rows.ok());
    return rows.ok() ? rows.value() : std::vector<poletable::PoleRow>{};
}

// Radernas id i Stolptabell efter: rader utan id får nästa lediga i tabellens ordning, givna id
// står kvar efter omöppning, dubbletter får nya, före har alltid id 0, indexet finns och
// kopieringen från före ger position + 1 och tömmer linhöjderna.
void testRowIds()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Radid", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    std::vector<poletable::PoleRow> rows = {poleRow("A", "1", "", "", "", "", "", ""), poleRow("B", "2", "", "", "", "", "", ""),
                                            poleRow("C", "3", "", "", "", "", "", ""), poleRow("D", "4", "", "", "", "", "", "")};
    rows[0].id = 5;
    rows[2].id = 9;
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    std::vector<poletable::PoleRow> back = afterRows(p);
    CHECK(back.size() == 4);
    if (back.size() == 4) {
        CHECK(back[0].id == 5 && back[1].id == 10 && back[2].id == 9 && back[3].id == 11);
        CHECK(back[1].pole == "B" && back[3].pole == "D");
    }

    // Ett dubblerat id får ett nytt, det första står kvar.
    rows[1].id = 5;
    rows[3].id = 9;
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    back = afterRows(p);
    if (back.size() == 4) {
        CHECK(back[0].id == 5 && back[2].id == 9);
        CHECK(back[1].id == 10 && back[3].id == 11);
    }

    // Före har alltid id 0, också när raderna skickas med id.
    std::vector<poletable::PoleRow> beforeRows = rows;
    beforeRows[0].id = 7;
    CHECK(projectdb::setPolesBefore(p, beforeRows).ok());
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value().size() == 4);
    if (before.ok())
        for (const poletable::PoleRow& row : before.value())
            CHECK(row.id == 0);
    CHECK(countIn(p, "SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name = 'pole_after_row_id'") == 1);

    // Givna id står kvar efter publicering och omöppning.
    const std::vector<poletable::PoleRow> expected = afterRows(p);
    CHECK(publishNow(p));
    const std::string path = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    CHECK(afterRows(reopened.value()) == expected);

    // Kopieringen från före ger id = position + 1 och tömmer linhöjderna.
    CHECK(projectdb::setSpanHeight(reopened.value(), lineheight::spanKey(5, 10), lineheight::Part::Outer, "12.3").ok());
    CHECK(projectdb::setTopAv(reopened.value(), 9, "265.9").ok());
    CHECK(countIn(reopened.value(), "SELECT count(*) FROM line_height_span") == 1);
    CHECK(countIn(reopened.value(), "SELECT count(*) FROM line_height_pole") == 1);
    CHECK(projectdb::copyBeforeToAfter(reopened.value()).ok());
    const std::vector<poletable::PoleRow> copied = afterRows(reopened.value());
    CHECK(copied.size() == 4);
    for (std::size_t i = 0; i < copied.size(); ++i)
        CHECK(copied[i].id == static_cast<std::int64_t>(i) + 1);
    CHECK(countIn(reopened.value(), "SELECT count(*) FROM line_height_span") == 0);
    CHECK(countIn(reopened.value(), "SELECT count(*) FROM line_height_pole") == 0);
    CHECK(storedOf(reopened.value()) == lineheight::StoredHeights{});
}

// Linhöjderna: tur och retur för de tre delarna och topplinans Av, borttagning med tom text,
// Invalid och NotFound utan ändring, och att ett spann går förbi en helt tom rad.
void testLineHeights()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Linhöjder", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(storedOf(p) == lineheight::StoredHeights{});

    // Rad 3 (id 3) är helt tom, så spannen går förbi den: {2, 4} i stället för {2, 3} och {3, 4}.
    std::vector<poletable::PoleRow> rows = twelveRows();
    rows[2] = poletable::PoleRow{};
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(afterRows(p).size() == 12 && afterRows(p)[2].id == 3);
    CHECK(storedOf(p) == lineheight::StoredHeights{});

    using lineheight::Part;
    using lineheight::spanKey;
    CHECK(projectdb::setSpanHeight(p, spanKey(5, 6), Part::Outer, "12.33").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(5, 6), Part::Middle, "12.33").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(5, 6), Part::Top, "22.63").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(6, 7), Part::Outer, "21.2").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(7, 6), Part::Middle, "21.2").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(6, 7), Part::Top, "31.17").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(2, 4), Part::Outer, "0").ok());
    CHECK(projectdb::setTopAv(p, 6, "265.9332").ok());
    CHECK(projectdb::setTopAv(p, 7, "-3.5").ok());

    const auto check = [&](projectdb::ProjectDb& q) {
        const lineheight::StoredHeights s = storedOf(q);
        CHECK(s.spans.size() == 3);
        CHECK(hasSpan(s, 5, 6, "12.33", "12.33", "22.63"));
        CHECK(hasSpan(s, 6, 7, "21.2", "21.2", "31.17"));
        CHECK(hasSpan(s, 2, 4, "0", "", ""));
        CHECK(s.topAv.size() == 2 && s.topAv.at(6) == "265.9332" && s.topAv.at(7) == "-3.5");
    };
    check(p);
    CHECK(publishNow(p));
    const std::string path = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    projectdb::ProjectDb& q = reopened.value();
    check(q);

    // Tom text tar bort värdet, och ett spann utan värden försvinner ur tabellen.
    CHECK(projectdb::setSpanHeight(q, spanKey(6, 7), Part::Top, "").ok());
    CHECK(hasSpan(storedOf(q), 6, 7, "21.2", "21.2", ""));
    CHECK(projectdb::setSpanHeight(q, spanKey(6, 7), Part::Outer, "").ok());
    CHECK(projectdb::setSpanHeight(q, spanKey(6, 7), Part::Middle, "").ok());
    CHECK(storedOf(q).spans.count(spanKey(6, 7)) == 0);
    CHECK(countIn(q, "SELECT count(*) FROM line_height_span WHERE row_a = 6 AND row_b = 7") == 0);
    CHECK(projectdb::setTopAv(q, 7, "").ok());
    CHECK(storedOf(q).topAv.count(7) == 0);
    CHECK(countIn(q, "SELECT count(*) FROM line_height_pole") == 1);

    // Invalid och NotFound ändrar ingenting och räknar inte upp revisionen.
    const lineheight::StoredHeights fixed = storedOf(q);
    const auto revision = q.revision();
    const auto invalid = [&](const core::Result<void>& r) { CHECK(!r.ok() && r.error().code == ErrorCode::Invalid); };
    const auto missing = [&](const core::Result<void>& r) { CHECK(!r.ok() && r.error().code == ErrorCode::NotFound); };
    invalid(projectdb::setSpanHeight(q, lineheight::SpanKey{0, 1}, Part::Outer, "1"));
    invalid(projectdb::setSpanHeight(q, lineheight::SpanKey{3, 3}, Part::Outer, "1"));
    invalid(projectdb::setSpanHeight(q, lineheight::SpanKey{7, 6}, Part::Outer, "1"));
    invalid(projectdb::setSpanHeight(q, spanKey(5, 6), Part::Outer, "12,3"));
    invalid(projectdb::setSpanHeight(q, spanKey(5, 6), Part::Outer, "-1"));
    invalid(projectdb::setSpanHeight(q, spanKey(5, 6), Part::Outer, "abc"));
    invalid(projectdb::setTopAv(q, 0, "1"));
    invalid(projectdb::setTopAv(q, -4, "1"));
    invalid(projectdb::setTopAv(q, 6, "1,5"));
    missing(projectdb::setSpanHeight(q, spanKey(5, 7), Part::Outer, "1"));
    missing(projectdb::setSpanHeight(q, spanKey(2, 3), Part::Outer, "1"));
    missing(projectdb::setSpanHeight(q, spanKey(3, 4), Part::Outer, "1"));
    missing(projectdb::setSpanHeight(q, spanKey(11, 13), Part::Outer, "1"));
    missing(projectdb::setTopAv(q, 99, "1"));
    missing(projectdb::setTopAv(q, 3, "1"));
    CHECK(storedOf(q) == fixed);
    CHECK(q.revision() == revision);
}

// Linhöjderna följer raderna i Stolptabell efter (planen 7.6 och 7.7): nytt Stolpnr, dubbletter och
// tomma Stolpnr ändrar inget, en infogad rad med data, en raderad rad och en tömd rad tar bort det som
// hängde på dem, och före, importen och sträckorna rör inget. Kopieringen från före tar bort allt.
void testLineHeightsFollowAfter()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Linhöjder följer efter", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    using lineheight::Part;
    using lineheight::spanKey;

    CHECK(projectdb::setPoles(p, Stage::After, twelveRows()).ok());
    std::vector<poletable::PoleRow> rows = afterRows(p);
    CHECK(rows.size() == 12 && rows[5].id == 6);
    CHECK(projectdb::setSpanHeight(p, spanKey(5, 6), Part::Outer, "12.33").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(6, 7), Part::Outer, "21.2").ok());
    CHECK(projectdb::setTopAv(p, 6, "265.9332").ok());
    const lineheight::StoredHeights base = storedOf(p);
    CHECK(base.spans.size() == 2 && base.topAv.size() == 1);

    // 1. Nytt Stolpnr: allt står kvar.
    rows[5].pole = "ST0379A";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(storedOf(p) == base);

    // 2. En dubblett och en rad utan Stolpnr: allt står kvar, och spannen går att skriva i.
    rows[6].pole = "ST0379";
    rows[7].pole = "";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(storedOf(p) == base);
    CHECK(projectdb::setSpanHeight(p, spanKey(6, 7), Part::Middle, "5").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(7, 8), Part::Middle, "6").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(6, 7), Part::Middle, "").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(7, 8), Part::Middle, "").ok());
    CHECK(storedOf(p) == base);
    rows[6].pole = "ST0380";
    rows[7].pole = "ST0381";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(storedOf(p) == base);

    // 3. En tom rad mellan id 5 och 6 får id 13 och rör inget. Får raden data tas {5, 6} bort.
    rows.insert(rows.begin() + 5, poletable::PoleRow{});
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    rows = afterRows(p);
    CHECK(rows.size() == 13 && rows[5].id == 13 && rows[4].id == 5 && rows[6].id == 6);
    CHECK(storedOf(p) == base);
    rows[5].pole = "ST0378A";
    rows[5].av = "300";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    {
        const lineheight::StoredHeights s = storedOf(p);
        CHECK(s.spans.count(spanKey(5, 6)) == 0);
        CHECK(hasSpan(s, 6, 7, "21.2", "", "") && s.topAv.count(6) == 1);
    }
    CHECK(projectdb::setSpanHeight(p, spanKey(5, 13), Part::Outer, "1").ok());
    CHECK(projectdb::setSpanHeight(p, spanKey(6, 13), Part::Outer, "2").ok());

    // 4. Raden med id 6 tas bort: dess spann och topplinans Av försvinner, och {7, 13} är nytt och tomt.
    rows = afterRows(p);
    rows.erase(rows.begin() + 6);
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    {
        const lineheight::StoredHeights s = storedOf(p);
        CHECK(s.spans.count(spanKey(6, 7)) == 0 && s.spans.count(spanKey(6, 13)) == 0);
        CHECK(s.topAv.count(6) == 0);
        CHECK(hasSpan(s, 5, 13, "1", "", ""));
        CHECK(s.spans.count(spanKey(7, 13)) == 0);
    }
    CHECK(projectdb::setSpanHeight(p, spanKey(7, 13), Part::Outer, "3").ok());
    CHECK(projectdb::setTopAv(p, 7, "1").ok());

    // 5. Alla fält i raden med id 7 töms (id kvar): dess spann och topplinans Av tas bort.
    rows = afterRows(p);
    CHECK(rows[6].id == 7);
    rows[6] = poletable::PoleRow{};
    rows[6].id = 7;
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    const lineheight::StoredHeights remaining = storedOf(p);
    CHECK(remaining.spans.size() == 1 && hasSpan(remaining, 5, 13, "1", "", ""));
    CHECK(remaining.topAv.empty());

    // 6. Före, importen och sträckorna lämnar linhöjderna orörda.
    CHECK(projectdb::setPolesBefore(p, tenDecimalRows()).ok());
    CHECK(storedOf(p) == remaining);
    CHECK(projectdb::importPolesBefore(p, tenDecimalRows(), sampleRecord(tenDecimalRows())).ok());
    CHECK(storedOf(p) == remaining);
    CHECK(projectdb::setAutoSettings(p, Stage::After, standardSettings()).ok());
    CHECK(storedOf(p) == remaining);

    // 7. Kopieringen från före tar bort allt.
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    CHECK(storedOf(p) == lineheight::StoredHeights{});
}

// Ett projekt från v0.6.0 (steg 1–7, user_version 7) migreras till steg 8: raderna i efter får
// row_id = position + 1 (också den tomma), indexet och de två tomma tabellerna finns, allt annat är
// orört, ett spann förbi den tomma raden går att spara och en ny rad sist får id 4.
void testMigrateFromStep7()
{
    const std::string path = join(g_share, "Från steg 7.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 7;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3)
VALUES (0, 'ST0378', '363', NULL, '348', NULL, NULL, '44.19', '255/262', '362', '360'),
       (1, '', NULL, NULL, NULL, NULL, NULL, NULL, '', NULL, NULL),
       (2, 'ST0379', NULL, '12', '320', NULL, NULL, '41.5', '', NULL, '5');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 7);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE row_id = position + 1") == 3);
    CHECK(countIn(p, "SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name = 'pole_after_row_id'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM line_height_span") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM line_height_pole") == 0);
    CHECK(storedOf(p) == lineheight::StoredHeights{});
    checkV040Data(p, false);
    std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 3);
    if (after.size() == 3) {
        CHECK(after[0].id == 1 && after[1].id == 2 && after[2].id == 3);
        CHECK(after[0].pole == "ST0378" && after[0].av == "363" && after[0].av2 == "362" && after[0].av3 == "360");
        CHECK(poletable::isEmptyRow(after[1]));
        CHECK(after[2].pole == "ST0379" && after[2].ah == "12" && after[2].av3 == "5");
    }

    // Ett spann förbi den tomma raden, och en ny rad sist får id 4.
    CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(1, 3), lineheight::Part::Outer, "12.5").ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    CHECK(hasSpan(storedOf(reopened.value()), 1, 3, "12.5", "", ""));
    after = afterRows(reopened.value());
    after.push_back(poleRow("ST0380", "300", "", "", "", "", "", ""));
    CHECK(projectdb::setPoles(reopened.value(), Stage::After, after).ok());
    const std::vector<poletable::PoleRow> grown = afterRows(reopened.value());
    CHECK(grown.size() == 4 && grown[3].id == 4 && grown[3].pole == "ST0380");
    CHECK(hasSpan(storedOf(reopened.value()), 1, 3, "12.5", "", ""));
}

// Ett projekt från v0.7.0 (steg 1–8, user_version 8) migreras till steg 9: coord_z_fas2 finns i
// pole_after men inte i pole_before, alla rader har tom zFas2 och allt annat, också linhöjderna, är
// orört. Ett värde i zFas2 sparas, publiceras och finns kvar efter omöppning.
void testMigrateFromStep8()
{
    const std::string path = join(g_share, "Från steg 8.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 8;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id)
VALUES (0, 'ST0378', '363', NULL, '348', NULL, NULL, '44.19', '255/262', '362', '360', 1),
       (1, '', NULL, NULL, NULL, NULL, NULL, NULL, '', NULL, NULL, 2),
       (2, 'ST0379', NULL, '12', '320', NULL, NULL, '41.5', '', NULL, '5', 3);
INSERT INTO line_height_span(row_a, row_b, outer_m, middle_m, top_m) VALUES (1, 3, '12.5', NULL, '7.25');
INSERT INTO line_height_pole(row_id, top_av) VALUES (3, '265.9');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 8);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('pole_after') WHERE name = 'coord_z_fas2'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('pole_before') WHERE name = 'coord_z_fas2'") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE coord_z_fas2 IS NULL") == 3);
    checkV040Data(p, false);
    std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 3);
    if (after.size() != 3)
        return;
    CHECK(after[0].id == 1 && after[1].id == 2 && after[2].id == 3);
    CHECK(after[0].zFas2.empty() && after[1].zFas2.empty() && after[2].zFas2.empty());
    CHECK(after[0].pole == "ST0378" && after[0].av == "363" && after[0].av2 == "362" && after[0].av3 == "360");
    CHECK(after[0].height == "44.19" && after[0].lkl == "255/262");
    CHECK(poletable::isEmptyRow(after[1]));
    CHECK(after[2].pole == "ST0379" && after[2].ah == "12" && after[2].av2.empty() && after[2].av3 == "5");
    CHECK(hasSpan(storedOf(p), 1, 3, "12.5", "", "7.25"));
    CHECK(storedOf(p).topAv.count(3) == 1);

    // Ett värde i zFas2 på första raden sparas, publiceras och finns kvar efter omöppning.
    after[0].zFas2 = "68.133";
    CHECK(projectdb::setPoles(p, Stage::After, after).ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    const std::vector<poletable::PoleRow> back = afterRows(reopened.value());
    CHECK(back.size() == 3);
    if (back.size() == 3) {
        CHECK(back[0].zFas2 == "68.133" && back[0].id == 1 && back[1].zFas2.empty() && back[2].zFas2.empty());
        CHECK(back[2].id == 3);
    }
    CHECK(hasSpan(storedOf(reopened.value()), 1, 3, "12.5", "", "7.25"));
    CHECK(storedOf(reopened.value()).topAv.count(3) == 1);
}

// Koordinat Z FAS2: sparas bara i efter (tur och retur, en rad med bara zFas2 sparas och får
// id), före sparar den aldrig, ogiltig text ger Invalid med kolumnens namn, kopieringen från före
// tömmer den, och en ändring av bara zFas2 rör varken linhöjderna eller de automatiska beräkningarna.
void testPoleZFas2()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Z FAS2", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    // Efter: värdet och en rad med bara zFas2 läses tillbaka exakt.
    std::vector<poletable::PoleRow> rows = {poleRow("A", "300", "", "", "", "", "50", ""),
                                            poleRow("", "", "", "", "", "", "", "")};
    rows[0].zFas2 = "73.0105";
    rows[1].zFas2 = "12.50";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    std::vector<poletable::PoleRow> back = afterRows(p);
    CHECK(back.size() == 2);
    if (back.size() == 2) {
        CHECK(back[0].zFas2 == "73.0105" && back[0].height == "50" && back[0].id > 0);
        CHECK(back[1].pole.empty() && back[1].zFas2 == "12.50" && back[1].id > 0 && back[1].id != back[0].id);
    }
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE coord_z_fas2 IS NOT NULL") == 2);

    // Före: värdet sparas inte.
    CHECK(projectdb::setPolesBefore(p, rows).ok());
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value().size() == 2);
    if (before.ok() && before.value().size() == 2) {
        CHECK(before.value()[0].zFas2.empty() && before.value()[1].zFas2.empty());
        CHECK(before.value()[0].height == "50");
    }

    // Fel: ogiltigt tal i efter och i före, och inget ändras.
    std::vector<poletable::PoleRow> bad = rows;
    bad[0].zFas2 = "abc";
    auto badAfter = projectdb::setPoles(p, Stage::After, bad);
    CHECK(!badAfter.ok() && badAfter.error().code == ErrorCode::Invalid);
    if (!badAfter.ok())
        CHECK(badAfter.error().message ==
              "Stolptabell efter har ett ogiltigt tal på rad 1 i kolumnen Koordinat Z FAS2.");
    CHECK(afterRows(p)[0].zFas2 == "73.0105");
    bad = rows;
    bad[0].height = "abc";
    auto badBefore = projectdb::setPolesBefore(p, bad);
    CHECK(!badBefore.ok() && badBefore.error().code == ErrorCode::Invalid);
    if (!badBefore.ok())
        CHECK(badBefore.error().message ==
              "Stolptabell före har ett ogiltigt tal på rad 1 i kolumnen Koordinat Z mark.");

    // Bara zFas2 ändras: linhöjderna och de automatiska beräkningarnas modified_utc är orörda.
    CHECK(projectdb::setPolesBefore(p, annexRows()).ok());
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 10);
    if (after.size() != 10)
        return;
    CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(4, 5), lineheight::Part::Outer, "12.33").ok());
    CHECK(projectdb::setTopAv(p, 5, "265.9332").ok());
    const lineheight::StoredHeights heights = storedOf(p);
    const std::string dummy = "2000-01-01T00:00:00Z";
    CHECK(p.local().exec("UPDATE normal_span SET modified_utc = '" + dummy + "'").ok());
    CHECK(p.local().exec("UPDATE line_calc SET modified_utc = '" + dummy + "'").ok());
    after[4].zFas2 = "70.5";
    after[6].zFas2 = "71";
    CHECK(projectdb::setPoles(p, Stage::After, after).ok());
    CHECK(storedOf(p) == heights);
    CHECK(countIn(p, "SELECT count(*) FROM normal_span WHERE modified_utc <> '" + dummy + "'") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM line_calc WHERE modified_utc <> '" + dummy + "'") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE coord_z_fas2 IS NOT NULL") == 2);
    checkAutoMatches(p);

    // Kopieringen från före tömmer zFas2 på alla rader.
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    back = afterRows(p);
    CHECK(back.size() == 10);
    for (const poletable::PoleRow& row : back)
        CHECK(row.zFas2.empty());
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE coord_z_fas2 IS NOT NULL") == 0);
}

// Koordinat Z mark från PoleMate (z_mark_source): flaggan sparas bara i efter, läses tillbaka, nollas
// när den tas bort, följer med publicering och omöppning, och kopieringen från före ger NULL.
void testPoleZMarkSource()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Z mark", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    // Efter: flaggan på rad 0 och 2, inte på rad 1.
    std::vector<poletable::PoleRow> rows = {poleRow("A", "300", "", "", "", "", "47.512", ""),
                                            poleRow("B", "300", "", "", "", "", "48", ""),
                                            poleRow("C", "300", "", "", "", "", "49.5", "")};
    rows[0].zMarkPoleMate = true;
    rows[2].zMarkPoleMate = true;
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    std::vector<poletable::PoleRow> back = afterRows(p);
    CHECK(back.size() == 3);
    if (back.size() == 3) {
        CHECK(back[0].zMarkPoleMate && !back[1].zMarkPoleMate && back[2].zMarkPoleMate);
        CHECK(back[0].height == "47.512" && back[2].height == "49.5");
    }
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE z_mark_source = 'polemate'") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE z_mark_source IS NULL") == 1);

    // Före: flaggan sparas aldrig, och före har ingen sådan kolumn.
    CHECK(projectdb::setPolesBefore(p, rows).ok());
    auto before = projectdb::polesBefore(p);
    CHECK(before.ok() && before.value().size() == 3);
    if (before.ok())
        for (const poletable::PoleRow& row : before.value())
            CHECK(!row.zMarkPoleMate);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('pole_before') WHERE name = 'z_mark_source'") == 0);

    // Flaggan följer med publicering och omöppning.
    CHECK(publishNow(p));
    const std::string path = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(path, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    projectdb::ProjectDb& q = reopened.value();
    back = afterRows(q);
    CHECK(back.size() == 3);
    if (back.size() == 3)
        CHECK(back[0].zMarkPoleMate && !back[1].zMarkPoleMate && back[2].zMarkPoleMate);

    // Flaggan tas bort: raden sparas utan den, och de andra står kvar.
    back[0].zMarkPoleMate = false;
    CHECK(projectdb::setPoles(q, Stage::After, back).ok());
    back = afterRows(q);
    CHECK(back.size() == 3 && !back[0].zMarkPoleMate && back[2].zMarkPoleMate);
    CHECK(countIn(q, "SELECT count(*) FROM pole_after WHERE z_mark_source = 'polemate'") == 1);

    // Kopieringen från före ger NULL på alla rader.
    CHECK(projectdb::copyBeforeToAfter(q).ok());
    back = afterRows(q);
    CHECK(back.size() == 3);
    for (const poletable::PoleRow& row : back)
        CHECK(!row.zMarkPoleMate);
    CHECK(countIn(q, "SELECT count(*) FROM pole_after WHERE z_mark_source IS NOT NULL") == 0);
}

// ---- Sammanslagningens indata ----

// Sammanslagningens indata per stolpe som de ligger i projektet.
std::vector<clashcalc::StoredPole> clashPolesOf(projectdb::ProjectDb& p)
{
    auto s = projectdb::clashPoles(p);
    CHECK(s.ok());
    return s.ok() ? s.value() : std::vector<clashcalc::StoredPole>{};
}

// Raderna i posterna, i ordning.
std::vector<std::int64_t> clashIds(projectdb::ProjectDb& p)
{
    std::vector<std::int64_t> ids;
    for (const clashcalc::StoredPole& pole : clashPolesOf(p))
        ids.push_back(pole.rowId);
    return ids;
}

// Förvalen utan rad, tur och retur, Invalid för ett ogiltigt tal och en ogiltig spänningsnivå utan
// ändring, tom spänningsnivå, och AccessDenied i ett skrivskyddat projekt.
void testClashSettings()
{
    const std::string path = join(g_share, "Sammanslagning inställningar.kalkyl");
    {
        auto created = projectdb::ProjectDb::create(path, "Sammanslagning inställningar", options());
        CHECK(created.ok());
        if (!created.ok())
            return;
        projectdb::ProjectDb& p = created.value();
        auto defaults = projectdb::clashSettings(p);
        CHECK(defaults.ok() && defaults.value() == clashcalc::StoredSettings{});
        CHECK(defaults.ok() && defaults.value().mode == clashcalc::CalcMode::New);
        CHECK(countIn(p, "SELECT count(*) FROM clash_settings") == 0);

        const clashcalc::StoredSettings full = fullClashSettings();
        CHECK(projectdb::setClashSettings(p, full).ok());
        auto back = projectdb::clashSettings(p);
        CHECK(back.ok() && back.value() == full);
        CHECK(countIn(p, "SELECT count(*) FROM clash_settings") == 1);

        // Ogiltigt ger Invalid och lämnar raden som den var.
        clashcalc::StoredSettings bad = full;
        bad.bundleHorizontalM = "abc";
        CHECK(projectdb::setClashSettings(p, bad).error().code == ErrorCode::Invalid);
        bad = full;
        bad.voltageKv = "400";
        CHECK(projectdb::setClashSettings(p, bad).error().code == ErrorCode::Invalid);
        bad = full;
        bad.bundleVerticalM = "-1";
        CHECK(projectdb::setClashSettings(p, bad).error().code == ErrorCode::Invalid);
        bad = full;
        bad.bundleHorizontalM = "1,5";
        CHECK(projectdb::setClashSettings(p, bad).error().code == ErrorCode::Invalid);
        back = projectdb::clashSettings(p);
        CHECK(back.ok() && back.value() == full);

        // Alla fem spänningsnivåerna och en tom går att spara, och läget Ny sparas som Ny.
        for (const char* kv : {"72.5", "145", "170", "245", "420", ""}) {
            clashcalc::StoredSettings s = full;
            s.voltageKv = kv;
            s.mode = clashcalc::CalcMode::New;
            CHECK(projectdb::setClashSettings(p, s).ok());
            back = projectdb::clashSettings(p);
            CHECK(back.ok() && back.value() == s);
        }
        CHECK(countIn(p, "SELECT count(*) FROM clash_settings") == 1);
        CHECK(projectdb::setClashSettings(p, full).ok());
        CHECK(publishNow(p));
        p.close();
    }
    auto opened = projectdb::ProjectDb::open(path, options(projectdb::Access::ReadOnly));
    CHECK(opened.ok());
    if (!opened.ok())
        return;
    projectdb::ProjectDb& ro = opened.value();
    auto back = projectdb::clashSettings(ro);
    CHECK(back.ok() && back.value() == fullClashSettings());
    CHECK(projectdb::setClashSettings(ro, clashcalc::StoredSettings{}).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::setClashPole(ro, fullClashPole(1)).error().code == ErrorCode::AccessDenied);
    CHECK(ro.revision() == 0);
    back = projectdb::clashSettings(ro);
    CHECK(back.ok() && back.value() == fullClashSettings());
}

// Tur och retur för posterna, en tom post tas bort, NotFound för en rad som inte finns och för en
// helt tom rad, och Invalid för id 0 och ogiltiga tal.
void testClashPoles()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Sammanslagning poster", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(clashPolesOf(p).empty());
    CHECK(projectdb::setPoles(p, Stage::After, twelveRows()).ok());

    CHECK(projectdb::setClashPole(p, fullClashPole(3)).ok());
    std::vector<clashcalc::StoredPole> stored = clashPolesOf(p);
    CHECK(stored.size() == 1 && stored[0] == fullClashPole(3));
    CHECK(projectdb::setClashPole(p, fullClashPole(1, "Annan")).ok());
    stored = clashPolesOf(p);
    CHECK(stored.size() == 2 && stored[0].rowId == 1 && stored[1].rowId == 3);
    CHECK(stored.size() == 2 && stored[0] == fullClashPole(1, "Annan"));

    // Hela posten ersätts, och bara delvis ifyllda poster med tomma fält sparas som de är.
    clashcalc::StoredPole partial;
    partial.rowId = 3;
    partial.phase1X = "1.25";
    CHECK(projectdb::setClashPole(p, partial).ok());
    stored = clashPolesOf(p);
    CHECK(stored.size() == 2 && stored[1] == partial);
    clashcalc::StoredPole typeOnly;
    typeOnly.rowId = 4;
    typeOnly.poleType = "Portal";
    CHECK(projectdb::setClashPole(p, typeOnly).ok());
    clashcalc::StoredPole tensionOnly;
    tensionOnly.rowId = 5;
    tensionOnly.chain = clashcalc::Chain::Tension;
    CHECK(projectdb::setClashPole(p, tensionOnly).ok());
    CHECK((clashIds(p) == std::vector<std::int64_t>{1, 3, 4, 5}));

    // En tom post (Häng, ingen stolptyp, inga tal) tar bort posten, också när den inte fanns.
    clashcalc::StoredPole empty;
    empty.rowId = 3;
    CHECK(clashcalc::isEmptyPole(empty));
    CHECK(projectdb::setClashPole(p, empty).ok());
    empty.rowId = 7;
    CHECK(projectdb::setClashPole(p, empty).ok());
    CHECK((clashIds(p) == std::vector<std::int64_t>{1, 4, 5}));

    // NotFound: en rad som inte finns och en helt tom rad.
    CHECK(projectdb::setClashPole(p, fullClashPole(99)).error().code == ErrorCode::NotFound);
    CHECK(projectdb::setClashPole(p, fullClashPole(99)).error().message ==
          "Raden finns inte längre i Stolptabell efter.");
    std::vector<poletable::PoleRow> rows = afterRows(p);
    rows.insert(rows.begin() + 5, poletable::PoleRow{});
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    rows = afterRows(p);
    CHECK(rows.size() == 13 && rows[5].id == 13 && poletable::isEmptyRow(rows[5]));
    CHECK(projectdb::setClashPole(p, fullClashPole(13)).error().code == ErrorCode::NotFound);

    // Invalid: id 0, id under 0 och ogiltiga tal, och inget ändras.
    const std::uint64_t revision = p.revision();
    CHECK(projectdb::setClashPole(p, fullClashPole(0)).error().code == ErrorCode::Invalid);
    CHECK(projectdb::setClashPole(p, fullClashPole(-2)).error().code == ErrorCode::Invalid);
    clashcalc::StoredPole bad = fullClashPole(2);
    bad.phase1X = "abc";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.chainLengthM[1] = "-2";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.chainWeightKg[2] = "3,5";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.extraWeightKg = "1e3";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.topHolderLengthM = "-0.1";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.topHolderWeightKg = "1,5";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.avM[1] = "abc";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    bad = fullClashPole(2);
    bad.topAvM = "265,9";
    CHECK(projectdb::setClashPole(p, bad).error().code == ErrorCode::Invalid);
    CHECK((clashIds(p) == std::vector<std::int64_t>{1, 4, 5}));
    CHECK(p.revision() == revision);

    // Bara egna Av eller kryssrutan Av FAS2 är en post som sparas (inte tom).
    clashcalc::StoredPole avOnly;
    avOnly.rowId = 6;
    avOnly.avM[2] = "-3";
    CHECK(!clashcalc::isEmptyPole(avOnly));
    CHECK(projectdb::setClashPole(p, avOnly).ok());
    clashcalc::StoredPole fas2Only;
    fas2Only.rowId = 7;
    fas2Only.topAvFromFas2 = true;
    CHECK(projectdb::setClashPole(p, fas2Only).ok());
    stored = clashPolesOf(p);
    CHECK((clashIds(p) == std::vector<std::int64_t>{1, 4, 5, 6, 7}));
    CHECK(stored.size() == 5 && stored[3] == avOnly && stored[4] == fas2Only);
    avOnly.avM[2].clear();
    CHECK(projectdb::setClashPole(p, avOnly).ok());
    fas2Only.topAvFromFas2 = false;
    CHECK(projectdb::setClashPole(p, fas2Only).ok());
    CHECK((clashIds(p) == std::vector<std::int64_t>{1, 4, 5}));

    // Topplinans Av skrivs med setTopAv och ligger kvar i line_height_pole.
    CHECK(projectdb::setTopAv(p, 1, "265.9").ok());
    CHECK(storedOf(p).topAv.count(1) == 1);
}

// Posterna följer Stolptabell efter: en raderad rad och en tömd rad tar sin post med sig, ett nytt
// Stolpnr, en infogad rad och enskilda tomma celler låter posterna stå kvar, kopieringen från före
// tömmer clash_pole men inte clash_settings, och före, importen, sträckorna, Dokumentation och
// linhöjderna rör ingenting.
void testClashFollowAfter()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Sammanslagning följer efter", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setPoles(p, Stage::After, twelveRows()).ok());
    std::vector<poletable::PoleRow> rows = afterRows(p);
    CHECK(rows.size() == 12 && rows[1].id == 2 && rows[5].id == 6);
    for (std::int64_t id : {2, 4, 6, 8})
        CHECK(projectdb::setClashPole(p, fullClashPole(id, ("Typ " + std::to_string(id)).c_str())).ok());
    CHECK(projectdb::setClashSettings(p, fullClashSettings()).ok());
    CHECK(projectdb::setTopAv(p, 4, "265.9").ok());
    const std::vector<clashcalc::StoredPole> base = clashPolesOf(p);
    CHECK(base.size() == 4);

    // 1. Nytt Stolpnr, dubblett och tomt Stolpnr: allt står kvar.
    rows[1].pole = "ST0375A";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(clashPolesOf(p) == base);
    rows[3].pole = rows[2].pole;
    rows[4].pole = "";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(clashPolesOf(p) == base);
    rows[3].pole = "ST0377";
    rows[4].pole = "ST0378";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(clashPolesOf(p) == base);

    // 2. En infogad tom rad och en infogad rad med data: posterna står kvar på sina id.
    rows.insert(rows.begin() + 2, poletable::PoleRow{});
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(clashPolesOf(p) == base);
    rows = afterRows(p);
    CHECK(rows.size() == 13 && rows[2].id == 13);
    rows[2].pole = "ST0376A";
    rows[2].av = "300";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(clashPolesOf(p) == base);

    // 3. Ett enskilt fält töms (raden har kvar data): posten står kvar.
    rows = afterRows(p);
    rows[1].av = "";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(clashPolesOf(p) == base);

    // 4. Raden med id 4 raderas: dess post och topplinans Av försvinner, de andra står kvar.
    rows = afterRows(p);
    const auto at4 = std::find_if(rows.begin(), rows.end(), [](const poletable::PoleRow& r) { return r.id == 4; });
    CHECK(at4 != rows.end());
    if (at4 == rows.end())
        return;
    rows.erase(at4);
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK((clashIds(p) == std::vector<std::int64_t>{2, 6, 8}));
    CHECK(storedOf(p).topAv.count(4) == 0);

    // 5. Raden med id 6 töms helt (id kvar): posten försvinner.
    rows = afterRows(p);
    for (poletable::PoleRow& row : rows) {
        if (row.id == 6) {
            row = poletable::PoleRow{};
            row.id = 6;
        }
    }
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK((clashIds(p) == std::vector<std::int64_t>{2, 8}));

    // 6. Före, importen, sträckorna, Dokumentation, linhöjderna och inställningen rör ingenting.
    const std::vector<clashcalc::StoredPole> remaining = clashPolesOf(p);
    CHECK(projectdb::setPolesBefore(p, tenDecimalRows()).ok());
    CHECK(clashPolesOf(p) == remaining);
    CHECK(projectdb::importPolesBefore(p, tenDecimalRows(), sampleRecord(tenDecimalRows())).ok());
    CHECK(clashPolesOf(p) == remaining);
    CHECK(projectdb::setAutoSettings(p, Stage::After, standardSettings()).ok());
    CHECK(clashPolesOf(p) == remaining);
    CHECK(projectdb::setDocValue(p, {"temp_max", "60", ""}).ok());
    CHECK(clashPolesOf(p) == remaining);
    CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(8, 9), lineheight::Part::Outer, "12.3").ok());
    CHECK(clashPolesOf(p) == remaining);
    auto settings = projectdb::clashSettings(p);
    CHECK(settings.ok() && settings.value() == fullClashSettings());

    // 7. Kopieringen från före tömmer posterna men inte den gemensamma raden.
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    CHECK(clashPolesOf(p).empty());
    CHECK(countIn(p, "SELECT count(*) FROM clash_pole") == 0);
    settings = projectdb::clashSettings(p);
    CHECK(settings.ok() && settings.value() == fullClashSettings());
    CHECK(countIn(p, "SELECT count(*) FROM clash_settings") == 1);
}

// Linorna ur Dokumentation: faslinan med aₙ ur den automatiska normalspannsberäkningen, en
// saknad topplina vänster ger ingen topplina, Samma ger top2 = top1, en egen topplina höger ger sin
// egen top2, och Konfigurationen ger Bundle (Quadruplex och okänt ger tomt svar).
void testClashLines()
{
    // Rena fall med handbyggda källor.
    {
        const projectdb::DocLineSources docs =
            makeDocs({{"phase_conductor", dotterel().name, ""},
                      {"tension_phase", "90", ""},
                      {"normal_span_phase", "314.6", ""},
                      {"temp_min", "-40", ""},
                      {"temp_max", "60", ""},
                      {"configuration", "Duplex", ""}});
        const clashcalc::DocLines lines = projectdb::clashLines(docs);
        CHECK(lines.missing.empty());
        CHECK(lines.phase.has_value());
        if (lines.phase) {
            CHECK(lines.phase->conductor && lines.phase->conductor->name == dotterel().name);
            CHECK(lines.phase->normalSpanM == std::optional<double>(314.6));
            CHECK(lines.phase->tensionMpa == std::optional<double>(90));
        }
        CHECK(!lines.top1.has_value() && !lines.top2.has_value());
        CHECK(lines.bundle == std::optional<clashcalc::Bundle>(clashcalc::Bundle::Duplex));
    }
    // Topplina vänster med höger Samma, höger tom och höger egen.
    {
        projectdb::DocLineSources docs = makeDocs({{"phase_conductor", dotterel().name, ""},
                                                   {"top_conductor_left", dotterel().name, ""},
                                                   {"tension_phase", "90", ""},
                                                   {"tension_top_left", "120", ""},
                                                   {"tension_top_right", "130", ""},
                                                   {"normal_span_phase", "314.6", ""},
                                                   {"normal_span_top_left", "300.1", ""},
                                                   {"normal_span_top_right", "290.2", ""},
                                                   {"temp_min", "-40", ""},
                                                   {"temp_max", "60", ""},
                                                   {"configuration", "Triplex", ""}});
        clashcalc::DocLines same = projectdb::clashLines(docs);
        CHECK(same.top1.has_value() && same.top2.has_value());
        CHECK(same.top1 && same.top2 && same.top1->normalSpanM == same.top2->normalSpanM);
        CHECK(same.top1 && same.top1->normalSpanM == std::optional<double>(300.1));
        CHECK(same.top1 && same.top2 && same.top1->tensionMpa == same.top2->tensionMpa);
        CHECK(same.bundle == std::optional<clashcalc::Bundle>(clashcalc::Bundle::Triplex));
        docs.values.push_back({"top_conductor_right", "Samma", ""});
        same = projectdb::clashLines(docs);
        CHECK(same.top1 && same.top2 && same.top1->normalSpanM == same.top2->normalSpanM);

        docs.values.back().value = dotterel().name;
        const clashcalc::DocLines own = projectdb::clashLines(docs);
        CHECK(own.top1.has_value() && own.top2.has_value());
        CHECK(own.top1 && own.top1->normalSpanM == std::optional<double>(300.1));
        CHECK(own.top2 && own.top2->normalSpanM == std::optional<double>(290.2));
        CHECK(own.top2 && own.top2->tensionMpa == std::optional<double>(130));

        // En topplina höger utan vänster ger ingen topplina.
        docs.values.erase(std::remove_if(docs.values.begin(), docs.values.end(),
                                         [](const projectdb::DocValue& v) { return v.key == "top_conductor_left"; }),
                          docs.values.end());
        const clashcalc::DocLines none = projectdb::clashLines(docs);
        CHECK(!none.top1.has_value() && !none.top2.has_value());
    }
    // Konfigurationen: Singel, Quadruplex, okänd och saknad.
    {
        const auto bundleOf = [](const char* text) {
            return projectdb::clashLines(makeDocs({{"configuration", text, ""}})).bundle;
        };
        CHECK(bundleOf("Singel") == std::optional<clashcalc::Bundle>(clashcalc::Bundle::Simplex));
        CHECK(bundleOf("Duplex") == std::optional<clashcalc::Bundle>(clashcalc::Bundle::Duplex));
        CHECK(bundleOf("Triplex") == std::optional<clashcalc::Bundle>(clashcalc::Bundle::Triplex));
        CHECK(!bundleOf("Quadruplex").has_value());
        CHECK(!bundleOf("Okänd").has_value());
        CHECK(!projectdb::clashLines(makeDocs({})).bundle.has_value());
    }
    // Saknade värden ger Missing-texterna en gång var, och faslinan finns ändå.
    {
        const clashcalc::DocLines lines = projectdb::clashLines(makeDocs({}));
        CHECK(lines.phase.has_value());
        CHECK(!lines.missing.empty());
        for (std::size_t i = 0; i < lines.missing.size(); ++i)
            for (std::size_t j = i + 1; j < lines.missing.size(); ++j)
                CHECK(lines.missing[i] != lines.missing[j]);
        CHECK(std::find(lines.missing.begin(), lines.missing.end(), "Fyll i Faslina i fliken Dokumentation.") !=
              lines.missing.end());
    }

    // Faslinan med aₙ ur den automatiska normalspannsberäkningen efter ombyggnad.
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Sammanslagning linor", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, curlew()).ok());
    CHECK(projectdb::setDocValue(p, {"tension_phase", "90", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_min", "-40", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_max", "60", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"configuration", "Singel", ""}).ok());
    CHECK(projectdb::setPolesBefore(p, annexRows()).ok());
    CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    auto docs = projectdb::docLineSources(p);
    CHECK(docs.ok());
    if (!docs.ok())
        return;
    std::optional<double> autoSpan;
    for (const auto& entry : docs.value().normalSpans)
        if (entry.first == "ns_calc_phase_after")
            autoSpan = entry.second;
    CHECK(autoSpan.has_value());
    const clashcalc::DocLines lines = projectdb::clashLines(docs.value());
    CHECK(lines.phase.has_value() && lines.phase->normalSpanM == autoSpan);
    CHECK(lines.phase && lines.phase->conductor && lines.phase->conductor->name == curlew().name);
    CHECK(lines.missing.empty());
    CHECK(lines.bundle == std::optional<clashcalc::Bundle>(clashcalc::Bundle::Simplex));
    CHECK(!lines.top1.has_value());
}

// Ett projekt från v0.8.0 (steg 1–9, user_version 9) migreras till det senaste steget: clash_settings och
// clash_pole är tomma, clashSettings ger förvalen, raderna, id, Koordinat Z FAS2 och linhöjderna är
// orörda, och ett sparat värde i vardera finns kvar efter publicering och omöppning.
void testMigrateFromStep9()
{
    const std::string path = join(g_share, "Från steg 9.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep9)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 9;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id, coord_z_fas2)
VALUES (0, 'ST0378', '363', NULL, '348', NULL, NULL, '44.19', '255/262', '362', '360', 1, '68.133'),
       (1, '', NULL, NULL, NULL, NULL, NULL, NULL, '', NULL, NULL, 2, NULL),
       (2, 'ST0379', NULL, '12', '320', NULL, NULL, '41.5', '', NULL, '5', 3, NULL);
INSERT INTO line_height_span(row_a, row_b, outer_m, middle_m, top_m) VALUES (1, 3, '12.5', NULL, '7.25');
INSERT INTO line_height_pole(row_id, top_av) VALUES (3, '265.9');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 9);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM clash_settings") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM clash_pole") == 0);
    auto defaults = projectdb::clashSettings(p);
    CHECK(defaults.ok() && defaults.value() == clashcalc::StoredSettings{});
    CHECK(clashPolesOf(p).empty());
    checkV040Data(p, false);
    std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 3);
    if (after.size() != 3)
        return;
    CHECK(after[0].id == 1 && after[1].id == 2 && after[2].id == 3);
    CHECK(after[0].zFas2 == "68.133" && after[1].zFas2.empty() && after[2].zFas2.empty());
    CHECK(after[0].pole == "ST0378" && after[0].av == "363" && after[0].av2 == "362" && after[0].av3 == "360");
    CHECK(poletable::isEmptyRow(after[1]));
    CHECK(after[2].pole == "ST0379" && after[2].ah == "12" && after[2].av3 == "5");
    CHECK(hasSpan(storedOf(p), 1, 3, "12.5", "", "7.25"));
    CHECK(storedOf(p).topAv.count(3) == 1);

    // Ett värde i vardera tabellen sparas, publiceras och finns kvar efter omöppning.
    CHECK(projectdb::setClashSettings(p, fullClashSettings()).ok());
    CHECK(projectdb::setClashPole(p, fullClashPole(1)).ok());
    CHECK(projectdb::setClashPole(p, fullClashPole(2)).error().code == ErrorCode::NotFound);
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    auto settings = projectdb::clashSettings(reopened.value());
    CHECK(settings.ok() && settings.value() == fullClashSettings());
    const std::vector<clashcalc::StoredPole> stored = clashPolesOf(reopened.value());
    CHECK(stored.size() == 1 && stored[0] == fullClashPole(1));
    CHECK(hasSpan(storedOf(reopened.value()), 1, 3, "12.5", "", "7.25"));
    after = afterRows(reopened.value());
    CHECK(after.size() == 3 && after[0].zFas2 == "68.133");
}

// Ett projekt med steg 10 (user_version 10, handtestets sammanslagning med topplinehållaren och
// kryssrutan i clash_settings) migreras till steg 11: de gemensamma värdena kopieras till varje
// post i clash_pole, kolumnerna försvinner ur clash_settings och läge, spänningsnivå och knippets
// avstånd står kvar. Allt finns kvar efter publicering och omöppning.
void testMigrateFromStep10()
{
    const std::string path = join(g_share, "Från steg 10.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep9)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep10)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 10;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id, coord_z_fas2)
VALUES (0, 'ST0378', '363', '350', '348', '6500000', '150000', '44.19', '', '362', '360', 1, '68.133'),
       (1, 'ST0379', '340', '345', '320', '6500300', '150000', '41.5', '', '341', '342', 2, '66.5');
INSERT INTO clash_settings(id, mode, voltage_kv, holder_m, holder_kg, bundle_h_m, bundle_v_m, same_swing)
VALUES (1, 'excel', '420', '0.1', '1', '0.39', '0.45', 1);
INSERT INTO clash_pole(row_id, chain, pole_type, fas1_x, fas1_z, fas3_x, fas3_z, top1_x, top1_z, top2_x, top2_z,
                       extra_kg, chain1_m, chain2_m, chain3_m, chain1_kg, chain2_kg, chain3_kg)
VALUES (1, 'suspension', 'B2', '-12', '0', '12', '0', '-6.85', '5', '6.85', '5', NULL, '4.2', '4.2', '4.2', '400', '400', '400'),
       (2, 'tension', '', '-12', '0', '12', '0', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 10);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('clash_settings') "
                     "WHERE name IN ('holder_m', 'holder_kg', 'same_swing')") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('clash_pole') "
                     "WHERE name IN ('holder_m', 'holder_kg', 'same_swing')") == 3);

    auto settings = projectdb::clashSettings(p);
    CHECK(settings.ok());
    if (settings.ok()) {
        CHECK(settings.value().mode == clashcalc::CalcMode::Excel);
        CHECK(settings.value().voltageKv == "420");
        CHECK(settings.value().bundleHorizontalM == "0.39" && settings.value().bundleVerticalM == "0.45");
    }
    std::vector<clashcalc::StoredPole> poles = clashPolesOf(p);
    CHECK(poles.size() == 2);
    if (poles.size() != 2)
        return;
    for (const clashcalc::StoredPole& pole : poles) {
        CHECK(pole.topHolderLengthM == "0.1");
        CHECK(pole.topHolderWeightKg == "1");
        CHECK(pole.sameSwingAsConductor);
    }
    CHECK(poles[0].poleType == "B2" && poles[0].chainLengthM[2] == "4.2" && poles[0].top2X == "6.85");
    CHECK(poles[1].chain == clashcalc::Chain::Tension);

    // Posten per stolpe skrivs och läses med de nya kolumnerna, och allt finns kvar efter omöppning.
    clashcalc::StoredPole changed = poles[0];
    changed.topHolderLengthM = "0.2";
    changed.sameSwingAsConductor = false;
    CHECK(projectdb::setClashPole(p, changed).ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    poles = clashPolesOf(reopened.value());
    CHECK(poles.size() == 2 && poles[0] == changed);
    CHECK(poles.size() == 2 && poles[1].topHolderLengthM == "0.1" && poles[1].sameSwingAsConductor);
    settings = projectdb::clashSettings(reopened.value());
    CHECK(settings.ok() && settings.value().voltageKv == "420");
    const std::vector<poletable::PoleRow> after = afterRows(reopened.value());
    CHECK(after.size() == 2 && after[0].zFas2 == "68.133" && after[1].pole == "ST0379");
}

// Ett projekt med steg 11 (user_version 11, handtestets sammanslagning med topplinans Av i
// line_height_pole) migreras till steg 12: clash_pole får de egna Av och kryssrutan (tomma och av,
// alltså länkat som förut), clash_span finns och är tom, och posterna, inställningen och
// linhöjderna står kvar. Ett eget värde och en egen linhöjd finns kvar efter publicering och omöppning.
void testMigrateFromStep11()
{
    const std::string path = join(g_share, "Från steg 11.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep9)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep10)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep11)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 11;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id, coord_z_fas2)
VALUES (0, 'ST0378', '363', '350', '348', '6500000', '150000', '44.19', '', '362', '360', 1, '68.133'),
       (1, 'ST0379', '340', '345', '320', '6500300', '150000', '41.5', '', '341', '342', 2, '66.5');
INSERT INTO clash_settings(id, mode, voltage_kv, bundle_h_m, bundle_v_m) VALUES (1, 'new', '420', '0.39', '0.45');
INSERT INTO clash_pole(row_id, chain, pole_type, fas1_x, fas1_z, fas3_x, fas3_z, top1_x, top1_z, top2_x, top2_z,
                       extra_kg, chain1_m, chain2_m, chain3_m, chain1_kg, chain2_kg, chain3_kg,
                       holder_m, holder_kg, same_swing)
VALUES (1, 'suspension', 'B2', '-12', '0', '12', '0', '-6.85', '5', '6.85', '5', NULL, '4.2', '4.2', '4.2',
        '400', '400', '400', '0.1', '1', 1);
INSERT INTO line_height_span(row_a, row_b, outer_m, middle_m, top_m) VALUES (1, 2, '12.5', '12.3', '22.63');
INSERT INTO line_height_pole(row_id, top_av) VALUES (1, '273.29');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 11);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('clash_pole') "
                     "WHERE name IN ('av1_m', 'av2_m', 'av3_m', 'top_av_m', 'top_av_fas2')") == 5);
    CHECK(countIn(p, "SELECT count(*) FROM clash_span") == 0);

    std::vector<clashcalc::StoredPole> poles = clashPolesOf(p);
    CHECK(poles.size() == 1);
    if (poles.size() != 1)
        return;
    CHECK(poles[0].poleType == "B2" && poles[0].topHolderLengthM == "0.1" && poles[0].sameSwingAsConductor);
    CHECK(poles[0].avM == (std::array<std::string, 3>{}) && poles[0].topAvM.empty() && !poles[0].topAvFromFas2);
    auto settings = projectdb::clashSettings(p);
    CHECK(settings.ok() && settings.value().voltageKv == "420");
    CHECK(hasSpan(storedOf(p), 1, 2, "12.5", "12.3", "22.63"));
    CHECK(storedOf(p).topAv.count(1) == 1);

    // Topplinans Av i Linhöjder är det länkade värdet.
    const std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 2);
    if (after.size() != 2)
        return;
    const clashcalc::PoleValues values = clashcalc::poleValues(after[0], &poles[0], storedOf(p));
    CHECK(values.topAv.text == "273.29" && values.topAv.source == clashcalc::ValueSource::Linked);

    // Ett eget Av och en egen linhöjd sparas och finns kvar efter omöppning.
    clashcalc::StoredPole changed = poles[0];
    changed.avM[1] = "300";
    changed.topAvM = "280";
    CHECK(projectdb::setClashPole(p, changed).ok());
    const clashcalc::StoredSpan own{lineheight::spanKey(1, 2), "14", ""};
    CHECK(projectdb::setClashSpan(p, own).ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    poles = clashPolesOf(reopened.value());
    CHECK(poles.size() == 1 && poles[0] == changed);
    auto spans = projectdb::clashSpans(reopened.value());
    CHECK(spans.ok() && spans.value().size() == 1 && spans.value()[0] == own);
    CHECK(hasSpan(storedOf(reopened.value()), 1, 2, "12.5", "12.3", "22.63"));
}

// Sammanslagningens egna linhöjder: tur och retur, ett tomt spann tas bort, Invalid för ogiltig
// nyckel och ogiltigt tal, NotFound för ett spann som inte är två grannrader, skrivskydd, och att
// posterna följer Stolptabell efter (raderad rad, infogad rad emellan, kopieringen från före).
void testClashSpans()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Sammanslagning spann", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    const auto spansOf = [&]() {
        auto s = projectdb::clashSpans(p);
        CHECK(s.ok());
        return s.ok() ? s.value() : std::vector<clashcalc::StoredSpan>{};
    };
    CHECK(spansOf().empty());
    CHECK(projectdb::setPoles(p, Stage::After, twelveRows()).ok());

    // Tur och retur, och ett tomt spann tas bort.
    const clashcalc::StoredSpan a{lineheight::spanKey(2, 3), "12.30", ""};
    const clashcalc::StoredSpan b{lineheight::spanKey(5, 6), "", "31.17"};
    CHECK(projectdb::setClashSpan(p, b).ok());
    CHECK(projectdb::setClashSpan(p, a).ok());
    CHECK((spansOf() == std::vector<clashcalc::StoredSpan>{a, b}));
    CHECK(projectdb::setClashSpan(p, clashcalc::StoredSpan{lineheight::spanKey(5, 6), "", ""}).ok());
    CHECK((spansOf() == std::vector<clashcalc::StoredSpan>{a}));
    CHECK(projectdb::setClashSpan(p, b).ok());

    // Invalid och NotFound ändrar inget och räknar inte upp revisionen.
    const std::uint64_t revision = p.revision();
    CHECK(projectdb::setClashSpan(p, {lineheight::SpanKey{3, 2}, "1", ""}).error().code == ErrorCode::Invalid);
    CHECK(projectdb::setClashSpan(p, {lineheight::spanKey(2, 3), "-1", ""}).error().code == ErrorCode::Invalid);
    CHECK(projectdb::setClashSpan(p, {lineheight::spanKey(2, 3), "", "1,5"}).error().code == ErrorCode::Invalid);
    CHECK(projectdb::setClashSpan(p, {lineheight::spanKey(2, 4), "10", ""}).error().code == ErrorCode::NotFound);
    CHECK(projectdb::setClashSpan(p, {lineheight::spanKey(2, 4), "10", ""}).error().message ==
          "Spannet finns inte längre i Stolptabell efter.");
    CHECK(p.revision() == revision);
    CHECK((spansOf() == std::vector<clashcalc::StoredSpan>{a, b}));

    // En rad infogad mellan 2 och 3 tar spannet 2–3, en raderad rad 6 tar spannet 5–6.
    std::vector<poletable::PoleRow> rows = afterRows(p);
    poletable::PoleRow inserted;
    inserted.pole = "ST0376A";
    rows.insert(rows.begin() + 2, inserted);
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK((spansOf() == std::vector<clashcalc::StoredSpan>{b}));
    rows = afterRows(p);
    rows.erase(std::remove_if(rows.begin(), rows.end(), [](const poletable::PoleRow& r) { return r.id == 6; }),
               rows.end());
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(spansOf().empty());

    // Kopieringen från före tömmer clash_span.
    CHECK(projectdb::setClashSpan(p, {lineheight::spanKey(1, 2), "9", "19"}).ok());
    CHECK(spansOf().size() == 1);
    CHECK(projectdb::setPolesBefore(p, twelveRows()).ok());
    CHECK(spansOf().size() == 1);
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    CHECK(spansOf().empty());
}

// ---- Lokal islast ----

// Indexet för islasten i Effective::fields (kInputFields-ordning: kedjans längd och vikt, minsta och
// största isspann, intervall, islast, antal spann).
constexpr std::size_t kIceField = 5;
constexpr std::size_t kSpanCountField = 6;

// En manuell beräkning med alla sju egna värden som arkets exempel (G3-G9, islasten 20 N/m).
localicecalc::StoredCalc manualIce(std::optional<std::int64_t> lineCalcId)
{
    localicecalc::StoredCalc c;
    c.kind = localicecalc::Kind::Manual;
    c.lineCalcId = lineCalcId;
    c.mode = linecalc::CalcMode::Excel;
    c.note = "Manuell åäö";
    c.own = {"3.6", "50", "165", "225", "5", "20", "11"};
    return c;
}

// En automatisk beräkning för spannet mellan raderna a och b, med tomma egna värden.
localicecalc::StoredCalc autoIce(std::int64_t a, std::int64_t b)
{
    localicecalc::StoredCalc c;
    c.kind = localicecalc::Kind::Automatic;
    c.rowA = a;
    c.rowB = b;
    return c;
}

// Beräkningarna som de ligger i projektet, i listans ordning.
std::vector<localicecalc::StoredCalc> iceCalcsOf(projectdb::ProjectDb& p)
{
    auto s = projectdb::localIceCalcs(p);
    CHECK(s.ok());
    return s.ok() ? s.value() : std::vector<localicecalc::StoredCalc>{};
}

// Sparar och svarar med id:t, eller 0 när det misslyckades.
std::int64_t saveIce(projectdb::ProjectDb& p, const localicecalc::StoredCalc& calc)
{
    auto id = projectdb::saveLocalIceCalc(p, calc);
    CHECK(id.ok());
    return id.ok() ? id.value() : 0;
}

// En beräkning utan tiderna, så att den går att jämföra med den som sparades.
localicecalc::StoredCalc withoutTimes(localicecalc::StoredCalc c)
{
    c.createdUtc.clear();
    c.modifiedUtc.clear();
    return c;
}

// Lokal islast: tur och retur för båda slagen, ordningen (automatiska i tabellens ordning, sedan
// manuella), läget, NULL och tom text, flaggan för normalspannet, Invalid och NotFound utan ändring,
// borttagningen och skrivskyddet.
void testLocalIceCalcs()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Lokal islast", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(iceCalcsOf(p).empty());
    CHECK(projectdb::localIceCalc(p, 1).ok() && !projectdb::localIceCalc(p, 1).value().has_value());
    CHECK(projectdb::setPoles(p, Stage::After, twelveRows()).ok());

    // Den manuella först, sedan de automatiska i omvänd tabellordning: listan ger ändå de automatiska
    // i tabellens ordning och sist den manuella.
    localicecalc::StoredCalc manual = manualIce(99);
    manual.id = saveIce(p, manual);
    CHECK(manual.id > 0);
    localicecalc::StoredCalc later = autoIce(4, 5);
    later.id = saveIce(p, later);
    localicecalc::StoredCalc earlier = autoIce(2, 3);
    earlier.mode = linecalc::CalcMode::Excel;
    earlier.note = "Spann åäö";
    earlier.own.minSpanM = "187.3";
    earlier.id = saveIce(p, earlier);
    const std::vector<localicecalc::StoredCalc> all = iceCalcsOf(p);
    CHECK(all.size() == 3);
    if (all.size() != 3)
        return;
    CHECK(withoutTimes(all[0]) == earlier && withoutTimes(all[1]) == later && withoutTimes(all[2]) == manual);
    CHECK(!all[0].createdUtc.empty() && all[0].createdUtc == all[0].modifiedUtc);
    // Ett manuellt spann pekar på en linberäkning utan främmande nyckel, och tomma texter är NULL.
    CHECK(all[2].lineCalcId == std::optional<std::int64_t>(99));
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc WHERE kind = 'automatic' AND chain_length_m IS NULL "
                     "AND ice_n_per_m IS NULL AND span_count IS NULL AND row_a IS NOT NULL AND line_calc_id IS NULL") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc WHERE kind = 'manual' AND row_a IS NULL AND row_b IS NULL") == 1);
    auto one = projectdb::localIceCalc(p, earlier.id);
    CHECK(one.ok() && one.value().has_value() && withoutTimes(*one.value()) == earlier);

    // Ändra: läget, flaggan, texterna och anteckningen. Tiden för skapandet står kvar.
    localicecalc::StoredCalc changed = later;
    changed.mode = linecalc::CalcMode::Excel;
    changed.note = "Ändrad";
    changed.spanCountFromNormalSpan = true;
    changed.own.iceNPerM = "25.5";
    CHECK(saveIce(p, changed) == changed.id);
    const std::vector<localicecalc::StoredCalc> after = iceCalcsOf(p);
    CHECK(after.size() == 3 && withoutTimes(after[1]) == changed && after[1].createdUtc == all[1].createdUtc);
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc WHERE span_count_from_normal_span = 1") == 1);
    changed.spanCountFromNormalSpan = false;
    changed.own.iceNPerM.clear();
    CHECK(saveIce(p, changed) == changed.id);
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc WHERE id = " + std::to_string(changed.id) +
                         " AND ice_n_per_m IS NULL AND span_count_from_normal_span = 0 AND mode = 'excel'") == 1);

    // Invalid och NotFound ändrar inget och räknar inte upp revisionen.
    const std::uint64_t revision = p.revision();
    const auto code = [&](const localicecalc::StoredCalc& c) -> std::optional<ErrorCode> {
        auto r = projectdb::saveLocalIceCalc(p, c);
        if (r.ok())
            return std::nullopt;
        return r.error().code;
    };
    auto duplicate = projectdb::saveLocalIceCalc(p, autoIce(4, 5));
    CHECK(!duplicate.ok() && duplicate.error().code == ErrorCode::Invalid &&
          duplicate.error().message == "Spannet har redan en Lokal islast.");
    auto notNeighbours = projectdb::saveLocalIceCalc(p, autoIce(4, 6));
    CHECK(!notNeighbours.ok() && notNeighbours.error().code == ErrorCode::NotFound &&
          notNeighbours.error().message == "Spannet finns inte längre i Stolptabell efter.");
    CHECK(code(autoIce(9, 99)) == ErrorCode::NotFound);
    CHECK(code(autoIce(5, 4)) == ErrorCode::Invalid);
    CHECK(code(autoIce(0, 4)) == ErrorCode::Invalid);
    localicecalc::StoredCalc wrong = autoIce(8, 9);
    wrong.lineCalcId = 1;
    CHECK(code(wrong) == ErrorCode::Invalid);
    wrong = manualIce(std::nullopt);
    wrong.rowA = 1;
    wrong.rowB = 2;
    CHECK(code(wrong) == ErrorCode::Invalid);
    wrong = manualIce(std::nullopt);
    wrong.spanCountFromNormalSpan = true;
    CHECK(code(wrong) == ErrorCode::Invalid);
    for (const char* bad : {"abc", "-1", "1,5x", "1e5"}) {
        wrong = manualIce(std::nullopt);
        wrong.own.iceNPerM = bad;
        CHECK(code(wrong) == ErrorCode::Invalid);
    }
    wrong = manualIce(std::nullopt);
    wrong.own.spanCount = "2.5";
    CHECK(code(wrong) == ErrorCode::Invalid);
    wrong = manualIce(std::nullopt);
    wrong.id = 4711;
    CHECK(code(wrong) == ErrorCode::NotFound);
    wrong = manual;
    wrong.kind = localicecalc::Kind::Automatic;
    wrong.rowA = 8;
    wrong.rowB = 9;
    wrong.lineCalcId.reset();
    CHECK(code(wrong) == ErrorCode::Invalid);
    CHECK(p.revision() == revision);
    CHECK(iceCalcsOf(p).size() == 3);

    // Ta bort: ett saknat id är inget fel.
    CHECK(projectdb::removeLocalIceCalc(p, earlier.id).ok());
    CHECK(projectdb::removeLocalIceCalc(p, earlier.id).ok());
    CHECK(projectdb::removeLocalIceCalc(p, 4711).ok());
    CHECK(iceCalcsOf(p).size() == 2);
    CHECK(publishNow(p));
    const std::string path = p.path();
    p.close();

    // Skrivskyddat: AccessDenied för spara och ta bort, och läsningarna fungerar.
    auto readOnly = projectdb::ProjectDb::open(path, options(projectdb::Access::ReadOnly));
    CHECK(readOnly.ok());
    if (!readOnly.ok())
        return;
    CHECK(iceCalcsOf(readOnly.value()).size() == 2);
    CHECK(projectdb::saveLocalIceCalc(readOnly.value(), autoIce(6, 7)).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::saveLocalIceCalc(readOnly.value(), changed).error().code == ErrorCode::AccessDenied);
    CHECK(projectdb::removeLocalIceCalc(readOnly.value(), manual.id).error().code == ErrorCode::AccessDenied);
    CHECK(iceCalcsOf(readOnly.value()).size() == 2);
}

// Automatiska beräkningar följer raderna i Stolptabell efter: en borttagen rad tar spannet, en rad
// infogad mellan två rader tar spannet mellan dem, ändrade tal och Stolpnr behåller beräkningen, och
// kopieringen från före tar alla automatiska men lämnar de manuella. Nyckeln är radernas id, så ett
// spann med en infogad rad får etiketten i tabellens ordning.
void testLocalIceFollowsRows()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Lokal islast följer raderna", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    std::vector<poletable::PoleRow> eight = twelveRows();
    eight.resize(8);
    CHECK(projectdb::setPoles(p, Stage::After, eight).ok());
    const auto idsOf = [&]() {
        std::vector<std::pair<std::int64_t, std::int64_t>> spans;
        for (const localicecalc::StoredCalc& c : iceCalcsOf(p))
            if (c.kind == localicecalc::Kind::Automatic)
                spans.emplace_back(c.rowA, c.rowB);
        return spans;
    };
    using Spans = std::vector<std::pair<std::int64_t, std::int64_t>>;
    saveIce(p, autoIce(4, 5));
    saveIce(p, autoIce(6, 7));
    saveIce(p, manualIce(std::nullopt));
    CHECK((idsOf() == Spans{{4, 5}, {6, 7}}));

    // Ändrade tal och Stolpnr behåller beräkningarna.
    std::vector<poletable::PoleRow> rows = afterRows(p);
    rows[3].av = "301";
    rows[3].pole = "ST0999";
    rows[6].pole = "ST0998";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK((idsOf() == Spans{{4, 5}, {6, 7}}));

    // En borttagen rad (id 5) tar spannet 4-5, och 6-7 står kvar.
    rows = afterRows(p);
    rows.erase(std::remove_if(rows.begin(), rows.end(), [](const poletable::PoleRow& r) { return r.id == 5; }),
               rows.end());
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK((idsOf() == Spans{{6, 7}}));

    // En rad infogad mellan 6 och 7 tar spannet 6-7. Spannet 7-9 går att välja och har etiketten i
    // tabellens ordning, eftersom den infogade raden har ett högre id än raden efter.
    rows = afterRows(p);
    poletable::PoleRow inserted;
    inserted.pole = "ST0379A";
    rows.insert(std::find_if(rows.begin(), rows.end(), [](const poletable::PoleRow& r) { return r.id == 7; }),
                inserted);
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    CHECK(idsOf().empty());
    const std::vector<poletable::PoleRow> withInserted = afterRows(p);
    std::int64_t insertedId = 0;
    for (const poletable::PoleRow& r : withInserted)
        if (r.pole == "ST0379A")
            insertedId = r.id;
    CHECK(insertedId > 8);
    const std::vector<projectdb::LocalIceSpanChoice> choices = projectdb::localIceSpanChoices(withInserted);
    CHECK(choices.size() == 7);
    const lineheight::SpanKey key = lineheight::spanKey(7, insertedId);
    const auto at = std::find_if(choices.begin(), choices.end(),
                                 [&](const projectdb::LocalIceSpanChoice& c) { return c.key == key; });
    CHECK(at != choices.end());
    if (at != choices.end())
        CHECK(at->label == "ST0379A–ST0998" && !at->spanM);
    CHECK(saveIce(p, autoIce(7, insertedId)) > 0);
    auto sources = projectdb::localIceSources(p);
    CHECK(sources.ok());
    if (sources.ok()) {
        const std::vector<localicecalc::StoredCalc> calcs = iceCalcsOf(p);
        const projectdb::LocalIceEvaluation ev = projectdb::evaluateLocalIce(sources.value(), calcs.front());
        CHECK(ev.linked.spanLabel == "ST0379A–ST0998");
    }

    // Kopieringen från före tar alla automatiska och lämnar den manuella.
    CHECK(projectdb::setPolesBefore(p, twelveRows()).ok());
    CHECK(!idsOf().empty());
    CHECK(projectdb::copyBeforeToAfter(p).ok());
    CHECK(idsOf().empty());
    CHECK(iceCalcsOf(p).size() == 1 && iceCalcsOf(p)[0].kind == localicecalc::Kind::Manual);
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc") == 1);
}

// Länken från en manuell beräkning till en linberäkning nollas när linberäkningen tas bort, och en
// automatisk linberäkning som återskapas med samma id i samma transaktion behåller länken.
void testLocalIceLinks()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Lokal islast länkar", opened))
        return;
    projectdb::ProjectDb& p = *opened;

    // removeLineCalc nollar länken, och en länk till en annan linberäkning står kvar.
    auto first = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::New)));
    auto second = projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::Excel)));
    CHECK(first.ok() && second.ok());
    if (!first.ok() || !second.ok())
        return;
    const std::int64_t toFirst = saveIce(p, manualIce(first.value()));
    const std::int64_t toSecond = saveIce(p, manualIce(second.value()));
    CHECK(projectdb::removeLineCalc(p, first.value()).ok());
    const auto linkOf = [&](std::int64_t id) {
        auto c = projectdb::localIceCalc(p, id);
        CHECK(c.ok() && c.value().has_value());
        return c.ok() && c.value() ? c.value()->lineCalcId : std::optional<std::int64_t>{};
    };
    CHECK(!linkOf(toFirst));
    CHECK(linkOf(toSecond) == std::optional<std::int64_t>(second.value()));

    // En automatisk linberäkning: länken nollas när läget stängs av och linberäkningen tas bort, och
    // länken blir inte tillbaka när läget slås på igen.
    CHECK(projectdb::setPoles(p, Stage::After, twelveRows()).ok());
    projectdb::AutoSettings settings;
    settings.enabled = true;
    settings.ranges[0] = {"ST0374", "ST0385"};
    CHECK(projectdb::setAutoSettings(p, Stage::After, settings).ok());
    std::int64_t autoLine = 0;
    auto calcs = projectdb::lineCalcs(p);
    CHECK(calcs.ok());
    if (calcs.ok())
        for (const projectdb::LineCalc& lc : calcs.value())
            if (lc.automatic && lc.automatic->stage == Stage::After && lc.automatic->wire == Wire::Phase)
                autoLine = lc.id;
    CHECK(autoLine > 0);
    const std::int64_t toAuto = saveIce(p, manualIce(autoLine));
    CHECK(linkOf(toAuto) == std::optional<std::int64_t>(autoLine));
    CHECK(projectdb::setAutoSettings(p, Stage::After, {}).ok());
    CHECK(countIn(p, "SELECT count(*) FROM line_calc WHERE id = " + std::to_string(autoLine)) == 0);
    CHECK(!linkOf(toAuto));
    CHECK(projectdb::setAutoSettings(p, Stage::After, settings).ok());
    CHECK(countIn(p, "SELECT count(*) FROM line_calc WHERE id = " + std::to_string(autoLine)) == 1);
    CHECK(!linkOf(toAuto));

    // Återskapas linberäkningen med samma id i synkningen (raden saknas men id:t är reserverat) behåller
    // länken sitt id. Raden tas bort direkt i filen för att efterlikna det läget.
    localicecalc::StoredCalc linked = manualIce(autoLine);
    const std::int64_t toRebuilt = saveIce(p, linked);
    CHECK(p.local().exec("DELETE FROM line_calc WHERE id = " + std::to_string(autoLine)).ok());
    CHECK(projectdb::setAutoSettings(p, Stage::After, settings).ok());
    CHECK(countIn(p, "SELECT count(*) FROM line_calc WHERE id = " + std::to_string(autoLine)) == 1);
    CHECK(linkOf(toRebuilt) == std::optional<std::int64_t>(autoLine));
}

// Facit A (planen 12.1): arkets 13 sparade rader som visade texter och oavrundade tal, i läget Excel.
struct IceFacit {
    double spanM;
    const char* force;
    const char* sag;
    const char* mall;
    double deltay0;
    double tension;
    double sagRaw;
    double mallRaw;
};
const IceFacit kIceFacit[] = {
    {165, "213", "5,17", "759", 213.56873259475438, 20397.271327927985, 5.172107254147934, 759.9055653477221},
    {170, "234", "5,45", "755", 234.39062380937756, 20517.89871806273, 5.458039419085976, 755.4379818804122},
    {175, "256", "5,74", "750", 256.45032268855783, 20641.039178825275, 5.749316881377766, 750.9311845064836},
    {180, "279", "6,04", "746", 279.6718575482208, 20769.205780843433, 6.045007273017709, 746.2971941997172},
    {185, "304", "6,34", "741", 304.1486627555031, 20899.885453489405, 6.345579036551978, 741.6308589103845},
    {190, "329", "6,64", "736", 329.56599119110905, 21040.617408646598, 6.6484503416954635, 736.6703979717968},
    {195, "356", "6,95", "731", 356.32677820457565, 21181.349363803798, 6.956444203304482, 731.7758530760798},
    {200, "384", "7,26", "726", 384.2090555013077, 21327.107460216605, 7.267746003021536, 726.7746003021535},
    {205, "413", "7,58", "721", 413.18811406853774, 21477.891697885032, 7.582069846084373, 721.6723232441997},
    {210, "443", "7,89", "716", 443.23474451329895, 21633.702076809073, 7.8991334628384395, 716.474690506888},
    {215, "474", "8,21", "711", 474.31528531040453, 21794.53859698873, 8.218658734291747, 711.1873431512598},
    {220, "506", "8,54", "705", 506.5532588910846, 21957.888187796183, 8.541349623240958, 705.8966630777653},
    {225, "539", "8,86", "700", 539.764270070788, 22126.26391985926, 8.866018940681958, 700.5249533378337},
};

// Läget Ny mot prototypen (planen 12.2): F, b och mallnumret per isspannslängd.
struct IceNewFacit {
    double spanM;
    double force;
    double sag;
    double mall;
};
const IceNewFacit kIceNewFacit[] = {
    {165, 213.513280, 5.171623, 759.834449}, {170, 234.404072, 5.458153, 755.453637},
    {175, 256.459322, 5.749390, 750.940717}, {180, 279.679575, 6.045068, 746.304652},
    {185, 304.062436, 6.344927, 741.554671}, {190, 329.602777, 6.648719, 736.700185},
    {195, 356.292950, 6.956205, 731.750698}, {200, 384.123022, 7.267157, 726.715728},
    {205, 413.080992, 7.581360, 721.604737}, {210, 443.153025, 7.898608, 716.427064},
    {215, 474.323665, 8.218711, 711.191863}, {220, 506.576053, 8.541488, 705.908058},
    {225, 539.892124, 8.866770, 700.584300},
};

// 241 mm² FeAl ATLE, linan i arket Lokal islast (planen 12.1).
conductor::Conductor atle()
{
    conductor::Conductor c;
    c.name = "241 mm² FeAl ATLE";
    c.type = "FeAl ATLE";
    c.areaMm2 = 241;
    c.diameterMm = 20.1;
    c.eInitialMpa = 91000;
    c.ePermanentMpa = 105000;
    c.eInitialLimitMpa = 170;
    c.eivConstant = 75;
    c.alphaE6PerC = 15;
    c.creepStrainPermille = 0.2;
    c.creepTempC = 13;
    c.weightNPerM = 11;
    c.breakingLoadKn = 123;
    return c;
}

// Sant när upplysningarna har en med texten.
bool hasIssueText(const projectdb::LocalIceEvaluation& ev, const std::string& text)
{
    return std::any_of(ev.calculation.issues.begin(), ev.calculation.issues.end(),
                       [&](const localicecalc::Issue& i) { return i.message == text; });
}

// Skriver upplysningarna när ett test väntade sig inga.
void printIssues(const projectdb::LocalIceEvaluation& ev)
{
    for (const localicecalc::Issue& i : ev.calculation.issues)
        std::cerr << "  upplysning " << static_cast<int>(i.kind) << " rad " << i.row << ": " << i.message << std::endl;
}

// Facit A genom ett helt projekt (planen 12.4): faslinan ATLE med σ₀ 90 och aₙ 265 ur tolv rader i
// automatiskt läge, kedjan 3,6 m och 50 kg ur Sammanslagningen och Lokal islast 20 N/m ur Dokumentation.
// Den automatiska räknar bara spannets längd och bortser från egna isspann. En manuell beräkning på
// samma linberäkning ger arkets 13 rader i läget Excel och prototypens i läget Ny, och islasten följer
// ByggPM, det egna värdet och förvalet. Sist provas koordinaterna, ett spann utanför normalspannet
// och en saknad linberäkning.
void testLocalIceEvaluate()
{
    std::optional<projectdb::ProjectDb> opened;
    if (!openTestProject("Lokal islast räknad", opened))
        return;
    projectdb::ProjectDb& p = *opened;
    CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, atle()).ok());
    CHECK(projectdb::setDocValue(p, {"tension_phase", "90", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_min", "-50", ""}).ok());
    CHECK(projectdb::setDocValue(p, {"temp_max", "50", ""}).ok());
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kLocalIceDocKey), "20", ""}).ok());
    std::vector<poletable::PoleRow> rows = twelveRows();
    for (poletable::PoleRow& row : rows)
        row.spanM = "265";
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    projectdb::AutoSettings settings;
    settings.enabled = true;
    settings.ranges[0] = {"ST0374", "ST0385"};
    CHECK(projectdb::setAutoSettings(p, Stage::After, settings).ok());
    // Kedjan 3,6 m och 50 kg i alla faser på raderna 6 och 7, som är ST0379 och ST0380.
    for (const std::int64_t row : {6, 7}) {
        clashcalc::StoredPole chain;
        chain.rowId = row;
        chain.chainLengthM = {"3.6", "3.6", "3.6"};
        chain.chainWeightKg = {"50", "50", "50"};
        CHECK(projectdb::setClashPole(p, chain).ok());
    }

    localicecalc::StoredCalc calc = autoIce(6, 7);
    calc.mode = linecalc::CalcMode::Excel;
    calc.own.minSpanM = "165";
    calc.own.maxSpanM = "225";
    calc.id = saveIce(p, calc);
    const auto evaluate = [&](const localicecalc::StoredCalc& c) {
        auto s = projectdb::localIceSources(p);
        CHECK(s.ok());
        return s.ok() ? projectdb::evaluateLocalIce(s.value(), c) : projectdb::LocalIceEvaluation{};
    };

    // Den automatiska: faslinans automatiska beräkning, kedjan ur Sammanslagningen, islasten ur ByggPM
    // och en rad med spannets längd. Egna isspann och eget intervall gäller inte i en automatisk.
    projectdb::LocalIceEvaluation ev = evaluate(calc);
    CHECK(ev.lineCalc && ev.lineCalc->automatic);
    CHECK(ev.basis && relClose(ev.basis->case11ForceN, 19000.004058867245, 1e-12));
    CHECK(ev.linked.spanLabel == "ST0379–ST0380" && ev.linked.spanM && *ev.linked.spanM == 265);
    CHECK(ev.linked.byggPmIceText == "20" && localicecalc::hasByggPmIce(calc.kind, ev.linked));
    CHECK(ev.linked.normalSpanCount == std::optional<int>(11) && ev.linked.spanInNormalSpan);
    CHECK(ev.effective.fields[0].text == "3.6" && ev.effective.fields[0].source == localicecalc::Source::Clash);
    CHECK(ev.effective.fields[1].text == "50");
    CHECK(ev.effective.fields[2].text == "265" && ev.effective.fields[2].source == localicecalc::Source::Span);
    CHECK(ev.effective.fields[3].text == "265" && ev.effective.fields[3].source == localicecalc::Source::Span);
    CHECK(ev.effective.fields[4].text == "5" && ev.effective.fields[4].source == localicecalc::Source::Default);
    CHECK(ev.effective.fields[kIceField].text == "20" &&
          ev.effective.fields[kIceField].source == localicecalc::Source::ByggPm);
    CHECK(ev.effective.fields[kSpanCountField].text == "11");
    CHECK(ev.calculation.result && ev.calculation.result->rows.size() == 1 &&
          ev.calculation.result->rows[0].spanM == 265);
    CHECK(ev.calculation.issues.empty());

    // Läget Excel: arkets 13 rader med en manuell beräkning på faslinans automatiska linberäkning.
    localicecalc::StoredCalc sheet = manualIce(ev.lineCalc ? std::optional<std::int64_t>(ev.lineCalc->id) : std::nullopt);
    ev = evaluate(sheet);
    CHECK(ev.calculation.result.has_value());
    if (!ev.calculation.result) {
        printIssues(ev);
        return;
    }
    CHECK(ev.calculation.issues.empty());
    if (!ev.calculation.issues.empty())
        printIssues(ev);
    const localicecalc::Result& excel = *ev.calculation.result;
    CHECK(excel.mode == linecalc::CalcMode::Excel && excel.rows.size() == 13);
    CHECK(relClose(excel.h0N, 19000.004058867245, 1e-12));
    for (std::size_t i = 0; i < excel.rows.size() && i < 13; ++i) {
        const localicecalc::Row& r = excel.rows[i];
        const IceFacit& f = kIceFacit[i];
        CHECK(r.spanM == f.spanM && r.computed);
        CHECK(localicecalc::forceText(r, excel.mode) == f.force);
        CHECK(localicecalc::sagText(r, excel.mode) == f.sag);
        CHECK(localicecalc::mallText(r, excel.mode) == f.mall);
        CHECK(relClose(r.forceN, f.deltay0, 1e-12) && relClose(r.tensionN, f.tension, 1e-12));
        CHECK(relClose(r.sagM, f.sagRaw, 1e-12) && relClose(r.mall, f.mallRaw, 1e-12));
    }

    // Läget Ny: H0 är linkraften i lastfall 11 ur linberäkningen räknad i läget Ny, bit för bit, och
    // raderna är bitlika med biblioteket och ligger nära prototypen.
    sheet.mode = linecalc::CalcMode::New;
    ev = evaluate(sheet);
    CHECK(ev.calculation.result.has_value() && ev.basis && ev.lineInput);
    if (!ev.calculation.result || !ev.basis || !ev.lineInput) {
        printIssues(ev);
        return;
    }
    const localicecalc::Result& fresh = *ev.calculation.result;
    const linecalc::LineCalculation line = linecalc::calculateLine(*ev.lineInput);
    CHECK(line.result && line.result->cases[10].forceN == fresh.h0N && ev.basis->case11ForceN == fresh.h0N);
    CHECK(relClose(fresh.h0N, 19000.004058867245, 1e-5));
    if (!relClose(fresh.h0N, 19000.004058867245, 1e-5))
        std::cerr << "  H0 i läget Ny avviker mer än 1e-5: " << fresh.h0N << std::endl;
    const localicecalc::Calculation same =
        localicecalc::calculateLocalIce(*ev.basis, localicecalc::textOf(ev.effective), linecalc::CalcMode::New);
    CHECK(same.result && same.result->rows.size() == fresh.rows.size());
    CHECK(fresh.rows.size() == 13);
    for (std::size_t i = 0; i < fresh.rows.size() && i < 13; ++i) {
        const localicecalc::Row& r = fresh.rows[i];
        const IceNewFacit& f = kIceNewFacit[i];
        CHECK(r.spanM == f.spanM && r.computed);
        CHECK(std::fabs(r.forceN - f.force) <= 0.01 && std::fabs(r.sagM - f.sag) <= 1e-4 &&
              std::fabs(r.mall - f.mall) <= 0.01);
        if (same.result && i < same.result->rows.size())
            CHECK(r.forceN == same.result->rows[i].forceN && r.tensionN == same.result->rows[i].tensionN &&
                  r.sagM == same.result->rows[i].sagM && r.mall == same.result->rows[i].mall);
    }
    CHECK(ev.calculation.issues.empty());

    // Islasten: egen islast går före ByggPM, tom egen text ger ByggPM igen, ett borttaget värde ger
    // förvalet och ett ogiltigt värde ger Missing utan resultat.
    calc.own.iceNPerM = "30";
    ev = evaluate(calc);
    CHECK(ev.effective.fields[kIceField].text == "30" &&
          ev.effective.fields[kIceField].source == localicecalc::Source::Preset);
    calc.own.iceNPerM.clear();
    ev = evaluate(calc);
    CHECK(ev.effective.fields[kIceField].text == "20" &&
          ev.effective.fields[kIceField].source == localicecalc::Source::ByggPm);
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kLocalIceDocKey), "", ""}).ok());
    ev = evaluate(calc);
    CHECK(ev.linked.byggPmIceText.empty() && !localicecalc::hasByggPmIce(calc.kind, ev.linked));
    CHECK(ev.effective.fields[kIceField].text == "10" &&
          ev.effective.fields[kIceField].source == localicecalc::Source::Default);
    CHECK(ev.calculation.result.has_value());
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kLocalIceDocKey), "-5", ""}).ok());
    ev = evaluate(calc);
    CHECK(!ev.calculation.result.has_value());
    CHECK(hasIssueText(ev, "Lokal islast i Dokumentation är inget giltigt tal. Rätta värdet där eller välj en islast här."));
    calc.own.iceNPerM = "20";
    ev = evaluate(calc);
    CHECK(ev.calculation.result.has_value());
    CHECK(!hasIssueText(ev, "Lokal islast i Dokumentation är inget giltigt tal. Rätta värdet där eller välj en islast här."));
    calc.own.iceNPerM.clear();
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kLocalIceDocKey), "20", ""}).ok());

    // En manuell beräkning med samma linberäkning använder aldrig ByggPM-värdet.
    localicecalc::StoredCalc manual = manualIce(ev.lineCalc ? std::optional<std::int64_t>(ev.lineCalc->id) : std::nullopt);
    manual.own.iceNPerM.clear();
    manual.mode = linecalc::CalcMode::New;
    ev = evaluate(manual);
    CHECK(ev.linked.byggPmIceText.empty() && !localicecalc::hasByggPmIce(manual.kind, ev.linked));
    CHECK(ev.effective.fields[kIceField].text == "10" &&
          ev.effective.fields[kIceField].source == localicecalc::Source::Default);
    CHECK(ev.calculation.result && ev.calculation.result->rows.size() == 13);
    manual.lineCalcId.reset();
    ev = evaluate(manual);
    CHECK(!ev.calculation.result && hasIssueText(ev, "Välj en linberäkning."));
    manual.lineCalcId = 4711;
    ev = evaluate(manual);
    CHECK(!ev.calculation.result && hasIssueText(ev, "Linberäkningen finns inte längre. Välj en annan."));

    // N = Normalspannet ger 11, och raden har spannets längd.
    calc.spanCountFromNormalSpan = true;
    ev = evaluate(calc);
    CHECK(ev.effective.fields[kSpanCountField].text == "11" &&
          ev.effective.fields[kSpanCountField].source == localicecalc::Source::NormalSpan);
    CHECK(ev.calculation.result && ev.calculation.result->rows.size() == 1 &&
          ev.calculation.result->rows[0].spanM == 265);
    calc.spanCountFromNormalSpan = false;

    // Spannets längd ur koordinaterna när Spannlängd föreg. är tom.
    rows = afterRows(p);
    for (std::size_t i = 0; i < rows.size(); ++i) {
        rows[i].spanM.clear();
        rows[i].north = std::to_string(6500000 + 265 * static_cast<int>(i)) + ".00";
        rows[i].east = "150000.00";
    }
    CHECK(projectdb::setPoles(p, Stage::After, rows).ok());
    ev = evaluate(calc);
    CHECK(ev.linked.spanM && std::fabs(*ev.linked.spanM - 265) < 1e-9);
    CHECK(ev.calculation.result && ev.calculation.result->rows.size() == 1);

    // Ett spann utanför faslinans normalspann (ST0374–ST0380) räknas ändå, med en varning.
    settings.ranges[0] = {"ST0374", "ST0380"};
    CHECK(projectdb::setAutoSettings(p, Stage::After, settings).ok());
    localicecalc::StoredCalc outside = autoIce(9, 10);
    outside.mode = linecalc::CalcMode::New;
    outside.own.chainLengthM = "3.6";
    outside.own.chainMassKg = "50";
    ev = evaluate(outside);
    CHECK(!ev.linked.spanInNormalSpan && ev.linked.normalSpanLabel == "ST0374–ST0380");
    CHECK(ev.calculation.result.has_value());
    CHECK(std::any_of(ev.calculation.issues.begin(), ev.calculation.issues.end(), [](const localicecalc::Issue& i) {
        return i.kind == localicecalc::IssueKind::Warning &&
               i.message == "Spannet ligger inte i faslinans normalspann (ST0374–ST0380).";
    }));

    // Utan automatiskt läge visar Dokumentation ingen linberäkning för faslinan efter ombyggnad.
    CHECK(projectdb::setAutoSettings(p, Stage::After, {}).ok());
    ev = evaluate(calc);
    CHECK(!ev.lineCalc && !ev.basis && !ev.calculation.result);
    CHECK(hasIssueText(ev, "Dokumentation visar ingen linberäkning för faslinan efter ombyggnad."));
    CHECK(ev.linked.normalSpanCount == std::nullopt &&
          ev.linked.normalSpanIssue == "Dokumentation visar inget normalspann för faslinan efter ombyggnad.");
}

// Ett projekt med steg 12 (user_version 12, som i commit 92c4292 med sammanslagning och linhöjder)
// migreras till det senaste steget: allt gammalt finns kvar, local_ice_calc finns och är tom, Lokal islast i
// Dokumentation saknas och ger förvalet 10 N/m, och beräkningarna och värdet i ByggPM (30) finns kvar
// efter publicering och omöppning.
void testMigrateFromStep12()
{
    const std::string path = join(g_share, "Från steg 12.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep9)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep10)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep11)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep12)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 12;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id, coord_z_fas2)
VALUES (0, 'ST0378', '363', '350', '348', '6500000', '150000', '44.19', '', '362', '360', 1, '68.133'),
       (1, 'ST0379', '340', '345', '320', '6500300', '150000', '41.5', '', '341', '342', 2, '66.5'),
       (2, 'ST0380', '330', '335', '310', '6500600', '150000', '40.5', '', '331', '332', 3, NULL);
INSERT INTO clash_settings(id, mode, voltage_kv, bundle_h_m, bundle_v_m) VALUES (1, 'new', '420', '0.39', '0.45');
INSERT INTO clash_pole(row_id, chain, pole_type, chain1_m, chain2_m, chain3_m, chain1_kg, chain2_kg, chain3_kg,
                       av1_m, top_av_m, top_av_fas2)
VALUES (1, 'suspension', 'B2', '3.6', '3.6', '3.6', '50', '50', '50', '300', '280', 1);
INSERT INTO clash_span(row_a, row_b, phase_h_m, top_h_m) VALUES (1, 2, '14', '19');
INSERT INTO line_height_span(row_a, row_b, outer_m, middle_m, top_m) VALUES (1, 2, '12.5', '12.3', '22.63');
INSERT INTO line_height_pole(row_id, top_av) VALUES (1, '273.29');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 12);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name = 'local_ice_calc'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc") == 0);
    CHECK(iceCalcsOf(p).empty());

    // Alla gamla rader står kvar orörda.
    const std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 3 && after[0].pole == "ST0378" && after[0].id == 1 && after[0].zFas2 == "68.133");
    CHECK(after.size() == 3 && after[2].id == 3 && after[2].zFas2.empty());
    CHECK(clashPolesOf(p).size() == 1 && clashPolesOf(p)[0].poleType == "B2" && clashPolesOf(p)[0].topAvFromFas2);
    auto settings = projectdb::clashSettings(p);
    CHECK(settings.ok() && settings.value().voltageKv == "420");
    auto clashSpans = projectdb::clashSpans(p);
    CHECK(clashSpans.ok() && clashSpans.value().size() == 1 && clashSpans.value()[0].phaseHeightM == "14");
    CHECK(hasSpan(storedOf(p), 1, 2, "12.5", "12.3", "22.63"));
    CHECK(storedOf(p).topAv.count(1) == 1);
    CHECK(readCalc(p, 1).note == "Linberäkning åäö");
    auto values = projectdb::docValues(p);
    CHECK(values.ok() && values.value().size() == 2);
    const auto hasKey = [](const std::vector<projectdb::DocValue>& v, std::string_view key) {
        return std::any_of(v.begin(), v.end(), [&](const projectdb::DocValue& d) { return d.key == key; });
    };
    CHECK(values.ok() && !hasKey(values.value(), projectdb::kLocalIceDocKey));

    // En automatisk och en manuell beräkning går att spara och läsa på det migrerade projektet, och
    // utan Lokal islast i Dokumentation ger islasten förvalet 10 N/m.
    localicecalc::StoredCalc automatic = autoIce(1, 2);
    automatic.id = saveIce(p, automatic);
    localicecalc::StoredCalc manual = manualIce(1);
    manual.id = saveIce(p, manual);
    std::vector<localicecalc::StoredCalc> saved = iceCalcsOf(p);
    CHECK(saved.size() == 2 && withoutTimes(saved[0]) == automatic && withoutTimes(saved[1]) == manual);
    {
        auto sources = projectdb::localIceSources(p);
        CHECK(sources.ok());
        if (sources.ok()) {
            const projectdb::LocalIceEvaluation ev = projectdb::evaluateLocalIce(sources.value(), automatic);
            CHECK(ev.linked.byggPmIceText.empty());
            CHECK(ev.effective.fields[kIceField].text == "10" &&
                  ev.effective.fields[kIceField].source == localicecalc::Source::Default);
        }
    }

    // Lokal islast i Dokumentation sparas, finns kvar efter publicering och omöppning och blir ByggPM-värdet.
    CHECK(projectdb::setDocValue(p, {std::string(projectdb::kLocalIceDocKey), "30", ""}).ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    saved = iceCalcsOf(reopened.value());
    CHECK(saved.size() == 2 && withoutTimes(saved[0]) == automatic && withoutTimes(saved[1]) == manual);
    auto reopenedValues = projectdb::docValues(reopened.value());
    CHECK(reopenedValues.ok() && hasKey(reopenedValues.value(), projectdb::kLocalIceDocKey));
    auto sources = projectdb::localIceSources(reopened.value());
    CHECK(sources.ok());
    if (sources.ok()) {
        const projectdb::LocalIceEvaluation ev = projectdb::evaluateLocalIce(sources.value(), automatic);
        CHECK(ev.linked.byggPmIceText == "30");
        CHECK(ev.effective.fields[kIceField].text == "30" &&
              ev.effective.fields[kIceField].source == localicecalc::Source::ByggPm);
        const projectdb::LocalIceEvaluation evManual = projectdb::evaluateLocalIce(sources.value(), manual);
        CHECK(evManual.linked.byggPmIceText.empty() && evManual.effective.fields[kIceField].text == "20");
    }
}

// Ett projekt med steg 13 (user_version 13, som i commit d113d35 med Lokal islast) migreras till steg 14:
// allt gammalt finns kvar (Stolptabell efter, en Lokal islast och Dokumentation), polemate_link och
// polemate_object finns och är tomma, ingen koppling läses, och en sparad koppling med två objekt
// finns kvar efter publicering och omöppning.
void testMigrateFromStep13()
{
    const std::string path = join(g_share, "Från steg 13.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep9)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep10)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep11)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep12)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep13)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 13;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id, coord_z_fas2)
VALUES (0, 'ST0378', '363', '350', '348', '6512240.85', '674000', '44.19', '', '362', '360', 1, '68.133'),
       (1, 'ST0379', '340', '345', '320', '6512300', '674060', '41.5', '', '341', '342', 2, '66.5'),
       (2, 'ST0380', '330', '335', '310', '6512360', '674120', '40.5', '', '331', '332', 3, NULL);
INSERT INTO local_ice_calc(id, kind, row_a, row_b, mode, note, ice_n_per_m, created_utc, modified_utc)
VALUES (1, 'automatic', 1, 2, 'new', 'Islast åäö', '25', '2026-12-15T10:00:00Z', '2026-12-15T10:00:00Z');
INSERT INTO doc_value(key, value, reference) VALUES ('local_ice', '30', '');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 13);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name IN "
                     "('polemate_link', 'polemate_object')") == 2);
    CHECK(countIn(p, "SELECT count(*) FROM polemate_link") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM polemate_object") == 0);
    auto none = projectdb::poleMateLink(p);
    CHECK(none.ok() && !none.value().has_value());

    // De gamla raderna står kvar orörda.
    const std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 3 && after[0].pole == "ST0378" && after[0].id == 1 && after[0].zFas2 == "68.133");
    CHECK(after.size() == 3 && after[0].north =="6512240.85" && after[2].id == 3 && after[2].zFas2.empty());
    CHECK(countIn(p, "SELECT count(*) FROM local_ice_calc") == 1);
    CHECK(textIn(p, "SELECT note FROM local_ice_calc WHERE id = 1") == "Islast åäö");
    CHECK(iceCalcsOf(p).size() == 1);
    CHECK(textIn(p, "SELECT value FROM doc_value WHERE key = 'local_ice'") == "30");

    // Projektet är oförändrat efter migreringen, och en sparad koppling följer med publiceringen.
    projectdb::PoleMateLink link;
    link.projectName = "Exempel åäö";
    link.keyPrefix = "kalkyl-3f9a12c4";
    link.revision = 7;
    link.objects = {{"kalkyl-3f9a12c4-stolpar", "poles", "abcdef0123456789", "none", "none", "2026-12-16T09:00:00Z"},
                    {"kalkyl-3f9a12c4-ledning", "line", "0123456789abcdef", "ready", "license_missing", ""}};
    CHECK(projectdb::setPoleMateLink(p, link, projectdb::LinkWrite::Modified).ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    auto back = projectdb::poleMateLink(reopened.value());
    CHECK(back.ok() && back.value().has_value());
    if (back.ok() && back.value()) {
        CHECK(back.value()->projectName == "Exempel åäö" && back.value()->revision == 7);
        CHECK(back.value()->objects.size() == 2);
    }
    CHECK(afterRows(reopened.value()).size() == 3);
}

// Ett projekt med steg 14 (user_version 14, som hos användaren, med polemate-tabellerna) migreras till steg 15:
// z_mark_source finns i pole_after men inte i pole_before, flaggan är falsk på alla rader, alla gamla data
// och kopplingen står kvar, och en satt flagga överlever sparning, publicering och omöppning.
void testMigrateFromStep14()
{
    const std::string path = join(g_share, "Från steg 14.kalkyl");
    if (!writeV040Project(path))
        return;
    {
        auto d = db::Database::open(path, db::OpenOptions{});
        CHECK(d.ok());
        if (!d.ok())
            return;
        bool ok = d.value().exec(std::string(projectdb::dev::kStep5)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep6)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep7)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep8)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep9)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep10)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep11)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep12)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep13)).ok();
        ok = ok && d.value().exec(std::string(projectdb::dev::kStep14)).ok();
        ok = ok && d.value().exec(R"sql(
PRAGMA user_version = 14;
INSERT INTO pole_after(position, pole, av, ah, span_m, coord_n, coord_e, coord_h, lkl, av2, av3, row_id, coord_z_fas2)
VALUES (0, 'ST0378', '363', '350', '348', '6512240.85', '674000', '44.19', '', '362', '360', 1, '68.133'),
       (1, 'ST0379', '340', '345', '320', '6512300', '674060', '41.5', '', '341', '342', 2, '66.5'),
       (2, 'ST0380', '330', '335', '310', '6512360', '674120', '40.5', '', '331', '332', 3, NULL);
INSERT INTO polemate_link(id, project_name, key_prefix, crs, zoomed, revision, linked_utc)
VALUES (1, 'Exempel åäö', 'kalkyl-3f9a12c4', 3006, 1, 4, '2026-12-16T09:00:00Z');
INSERT INTO polemate_object(key, role, signature, profile, point_cloud)
VALUES ('kalkyl-3f9a12c4-ledning', 'line', '0123456789abcdef', 'ready', 'none'),
       ('kalkyl-3f9a12c4-stolpar', 'poles', 'abcdef0123456789', 'none', 'none');
INSERT INTO doc_value(key, value, reference) VALUES ('local_ice', '30', '');
)sql").ok();
        CHECK(ok);
        if (!ok)
            return;
    }
    CHECK(scalar(path, "PRAGMA user_version") == 14);

    auto opened = projectdb::ProjectDb::open(path, options());
    CHECK(opened.ok());
    if (!opened.ok()) {
        std::cerr << opened.error().message << " / " << opened.error().detail << std::endl;
        return;
    }
    projectdb::ProjectDb& p = opened.value();
    CHECK(countIn(p, "PRAGMA user_version") == projectdb::kSchemaVersion);
    CHECK(projectdb::kSchemaVersion == 15);
    CHECK(countIn(p, kSchemaTablesSql) == 25);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('pole_after') WHERE name = 'z_mark_source'") == 1);
    CHECK(countIn(p, "SELECT count(*) FROM pragma_table_info('pole_before') WHERE name = 'z_mark_source'") == 0);
    CHECK(countIn(p, "SELECT count(*) FROM pole_after WHERE z_mark_source IS NOT NULL") == 0);

    // De gamla raderna står kvar och flaggan är falsk.
    std::vector<poletable::PoleRow> after = afterRows(p);
    CHECK(after.size() == 3);
    if (after.size() != 3)
        return;
    CHECK(after[0].pole == "ST0378" && after[0].id == 1 && after[0].zFas2 == "68.133" && after[0].height == "44.19");
    CHECK(after[1].north == "6512300" && after[2].id == 3 && after[2].zFas2.empty());
    for (const poletable::PoleRow& row : after)
        CHECK(!row.zMarkPoleMate);
    CHECK(textIn(p, "SELECT value FROM doc_value WHERE key = 'local_ice'") == "30");

    // Kopplingen står kvar.
    auto link = projectdb::poleMateLink(p);
    CHECK(link.ok() && link.value().has_value());
    if (link.ok() && link.value()) {
        CHECK(link.value()->projectName == "Exempel åäö" && link.value()->revision == 4);
        CHECK(link.value()->objects.size() == 2);
    }

    // En satt flagga sparas, publiceras och finns kvar efter omöppning.
    after[1].zMarkPoleMate = true;
    CHECK(projectdb::setPoles(p, Stage::After, after).ok());
    CHECK(afterRows(p)[1].zMarkPoleMate);
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    auto reopened = projectdb::ProjectDb::open(reopenPath, options());
    CHECK(reopened.ok());
    if (!reopened.ok())
        return;
    const std::vector<poletable::PoleRow> again = afterRows(reopened.value());
    CHECK(again.size() == 3);
    if (again.size() == 3) {
        CHECK(!again[0].zMarkPoleMate && again[1].zMarkPoleMate && !again[2].zMarkPoleMate);
        CHECK(again[1].id == 2 && again[0].zFas2 == "68.133");
    }
    auto linkAgain = projectdb::poleMateLink(reopened.value());
    CHECK(linkAgain.ok() && linkAgain.value().has_value() && linkAgain.value()->objects.size() == 2);
}

// Kopplingen till PoleMate: tur och retur med två objekt (nycklarna i ordning, standardvärden, tidsstämpel
// som sätts när linkedUtc är tom), att setPoleMateLink ersätter allt, ogiltiga värden ger Invalid utan
// ändring, Quiet räknar inte upp revisionen men Modified gör det, och clearPoleMateLink tömmer båda
// tabellerna. Ett skrivskyddat projekt ger AccessDenied i alla skrivvägar.
void testPoleMateLink()
{
    const std::string path = join(g_share, "PoleMate.kalkyl");
    auto created = projectdb::ProjectDb::create(path, "PoleMate", options());
    CHECK(created.ok());
    if (!created.ok())
        return;
    projectdb::ProjectDb& p = created.value();
    CHECK(publishNow(p));
    CHECK(!p.isModified());

    // Ingen koppling från början, och att tömma den är ingen ändring.
    auto none = projectdb::poleMateLink(p);
    CHECK(none.ok() && !none.value().has_value());
    CHECK(projectdb::clearPoleMateLink(p).ok());
    CHECK(p.revision() == 0 && !p.isModified());

    projectdb::PoleMateLink link;
    link.projectName = "Exempel åäö";
    link.keyPrefix = "kalkyl-3f9a12c4";
    link.objects = {{"kalkyl-3f9a12c4-ledning", "line", "", "none", "none", ""},
                    {"kalkyl-3f9a12c4-stolpar", "poles", "00ff00ff00ff00ff", "requested", "failed", "2026-12-16T09:00:00Z"}};

    // Modified räknas som en ändring och sätter linkedUtc när den är tom.
    const std::uint64_t r0 = p.revision();
    CHECK(projectdb::setPoleMateLink(p, link, projectdb::LinkWrite::Modified).ok());
    CHECK(p.revision() == r0 + 1 && p.isModified());
    auto back = projectdb::poleMateLink(p);
    CHECK(back.ok() && back.value().has_value());
    if (back.ok() && back.value()) {
        const projectdb::PoleMateLink& b = *back.value();
        CHECK(b.projectName == "Exempel åäö" && b.keyPrefix == "kalkyl-3f9a12c4");
        CHECK(b.crs == 3006 && !b.zoomed && b.revision == 0 && b.syncedUtc.empty());
        CHECK(!b.linkedUtc.empty());
        CHECK(b.objects.size() == 2);
        if (b.objects.size() == 2) {
            // Nyckelordning: ledning före stolpar.
            CHECK(b.objects[0].key == "kalkyl-3f9a12c4-ledning" && b.objects[0].role == "line");
            CHECK(b.objects[0].profile == "none" && b.objects[0].pointCloud == "none" &&
                  b.objects[0].signature.empty() && b.objects[0].syncedUtc.empty());
            CHECK(b.objects[1].key == "kalkyl-3f9a12c4-stolpar" && b.objects[1].role == "poles");
            CHECK(b.objects[1].signature == "00ff00ff00ff00ff" && b.objects[1].profile == "requested" &&
                  b.objects[1].pointCloud == "failed" && b.objects[1].syncedUtc == "2026-12-16T09:00:00Z");
        }
    }
    CHECK(publishNow(p));
    CHECK(!p.isModified());

    // Quiet skriver bokföringen utan att projektet blir ändrat, och ersätter allt.
    projectdb::PoleMateLink quiet = back.value().value_or(link);
    quiet.zoomed = true;
    quiet.revision = 9;
    quiet.syncedUtc = "2026-12-16T09:30:00Z";
    quiet.crs = 3006;
    quiet.objects.resize(1);
    quiet.objects[0].profile = "ready";
    quiet.objects[0].pointCloud = "ready";
    const std::uint64_t r1 = p.revision();
    CHECK(projectdb::setPoleMateLink(p, quiet, projectdb::LinkWrite::Quiet).ok());
    CHECK(p.revision() == r1 && !p.isModified());
    auto again = projectdb::poleMateLink(p);
    CHECK(again.ok() && again.value().has_value());
    if (again.ok() && again.value()) {
        CHECK(again.value()->zoomed && again.value()->revision == 9);
        CHECK(again.value()->syncedUtc == "2026-12-16T09:30:00Z");
        CHECK(again.value()->linkedUtc == quiet.linkedUtc);
        CHECK(again.value()->objects.size() == 1 && again.value()->objects[0].profile == "ready" &&
              again.value()->objects[0].pointCloud == "ready");
    }

    // Den tysta bokföringen följer med vid nästa Spara och finns kvar efter omöppning.
    CHECK(projectdb::setDocValue(p, {"temp_max", "40", ""}).ok());
    CHECK(publishNow(p));
    const std::string reopenPath = p.path();
    p.close();
    {
        auto reopened = projectdb::ProjectDb::open(reopenPath, options());
        CHECK(reopened.ok());
        if (!reopened.ok())
            return;
        auto kept = projectdb::poleMateLink(reopened.value());
        CHECK(kept.ok() && kept.value().has_value() && kept.value()->revision == 9 && kept.value()->zoomed);
        CHECK(kept.ok() && kept.value() && kept.value()->objects.size() == 1);

        // Ogiltiga värden ger Invalid och ändrar ingenting eller räknar upp revisionen.
        projectdb::ProjectDb& q = reopened.value();
        const std::uint64_t r2 = q.revision();
        const auto invalid = [&](const projectdb::PoleMateLink& bad) {
            auto r = projectdb::setPoleMateLink(q, bad, projectdb::LinkWrite::Modified);
            CHECK(!r.ok() && r.error().code == ErrorCode::Invalid);
        };
        projectdb::PoleMateLink bad = link;
        bad.projectName = "  ";
        invalid(bad);
        bad = link;
        bad.keyPrefix.clear();
        invalid(bad);
        bad = link;
        bad.revision = -1;
        invalid(bad);
        bad = link;
        bad.crs = 0;
        invalid(bad);
        bad = link;
        bad.objects[0].key.clear();
        invalid(bad);
        bad = link;
        bad.objects[1].key = bad.objects[0].key;
        invalid(bad);
        bad = link;
        bad.objects[0].profile = "klar";
        invalid(bad);
        bad = link;
        bad.objects[0].pointCloud = "klar";
        invalid(bad);
        CHECK(q.revision() == r2);
        auto unchanged = projectdb::poleMateLink(q);
        CHECK(unchanged.ok() && unchanged.value() && unchanged.value()->objects.size() == 1 &&
              unchanged.value()->revision == 9);

        // clearPoleMateLink tömmer båda tabellerna och räknas som en ändring.
        CHECK(projectdb::clearPoleMateLink(q).ok());
        CHECK(q.revision() == r2 + 1);
        CHECK(countIn(q, "SELECT count(*) FROM polemate_link") == 0);
        CHECK(countIn(q, "SELECT count(*) FROM polemate_object") == 0);
        auto cleared = projectdb::poleMateLink(q);
        CHECK(cleared.ok() && !cleared.value().has_value());

        // En koppling går att skriva igen, med ett helt nytt objektval.
        CHECK(projectdb::setPoleMateLink(q, link, projectdb::LinkWrite::Quiet).ok());
        CHECK(countIn(q, "SELECT count(*) FROM polemate_object") == 2);
        CHECK(publishNow(q));
    }

    // Skrivskyddat: båda skrivvägarna och clear ger AccessDenied, och läsningen fungerar.
    auto ro = projectdb::ProjectDb::open(reopenPath, options(projectdb::Access::ReadOnly));
    CHECK(ro.ok());
    if (!ro.ok())
        return;
    projectdb::ProjectDb& r = ro.value();
    CHECK(projectdb::poleMateLink(r).ok());
    const auto denied = [](const core::Result<void>& res) {
        CHECK(!res.ok() && res.error().code == ErrorCode::AccessDenied);
    };
    denied(projectdb::setPoleMateLink(r, link, projectdb::LinkWrite::Modified));
    denied(projectdb::setPoleMateLink(r, link, projectdb::LinkWrite::Quiet));
    denied(projectdb::clearPoleMateLink(r));
    CHECK(r.revision() == 0);
    auto stillThere = projectdb::poleMateLink(r);
    CHECK(stillThere.ok() && stillThere.value() && stillThere.value()->objects.size() == 2);
}

// Provprojektet för röktestet: ligger kvar i KALKYL_PROV_DIR och är stängt och olåst. Det har
// Faslina CURLEW och exempel B, kopplad till både före- och efterraden.
void testProvProject()
{
    const std::string dir = platform::absolutePath(KALKYL_PROV_DIR);
    CHECK(platform::ensureDirectory(dir).ok());
    const std::string path = join(dir, "Prov åäö.kalkyl");
    CHECK(platform::removeFile(path).ok());
    CHECK(platform::removeFile(path + ".lock").ok());
    {
        auto created = projectdb::ProjectDb::create(path, "Prov åäö", options());
        CHECK(created.ok());
        if (!created.ok())
            return;
        projectdb::ProjectDb& p = created.value();
        CHECK(projectdb::setDocConductor(p, projectdb::kPhaseConductorKey, curlew()).ok());
        projectdb::NormalSpan ns;
        ns.note = "Exempel B";
        ns.poles = exampleB();
        auto id = projectdb::saveNormalSpan(p, ns, "ns_calc_phase_before");
        CHECK(id.ok());
        if (id.ok())
            CHECK(projectdb::linkNormalSpan(p, id.value(), "ns_calc_phase_after").ok());
        // Värdena som en kopplad linberäkning hämtar, och två linberäkningar: en kopplad på
        // före-raden och en manuell T1 i läget Excel på efter-raden.
        CHECK(projectdb::setDocValue(p, {"tension_phase", "90", ""}).ok());
        CHECK(projectdb::setDocValue(p, {"normal_span_phase", "314.6", ""}).ok());
        CHECK(projectdb::setDocValue(p, {"temp_min", "-40", ""}).ok());
        CHECK(projectdb::setDocValue(p, {"temp_max", "60", ""}).ok());
        CHECK(projectdb::saveLineCalc(p, linkedCalc("line_calc_phase_before")).ok());
        CHECK(projectdb::saveLineCalc(p, manualCalc(t1Input(linecalc::CalcMode::Excel)),
                                      "line_calc_phase_after")
                  .ok());
        // Stolptabell före med bilaga A, och automatiskt läge med faslinan ST0102–ST0107 och
        // topplinorna ST0101–ST0108. De lagrade beräkningarna ovan vilar på de tagna raderna.
        CHECK(projectdb::setPolesBefore(p, annexRows()).ok());
        CHECK(projectdb::setAutoSettings(p, Stage::Before, standardSettings()).ok());
        // Stolptabell efter: en kopia där ST0104 har spannlängden 365 och ST0105 295, med ST0110
        // (spannlängd 260) tillagd. Sträckorna och läget följer med kopian.
        CHECK(projectdb::copyBeforeToAfter(p).ok());
        std::vector<poletable::PoleRow> after = annexRows();
        after[4].spanM = "365";
        after[5].spanM = "295";
        after.push_back(poleRow("ST0110", "270", "270", "260", "6508990.00", "411570.00", "39.0", ""));
        // Koordinat Z FAS2 på ST0104 (Z mark 47.5, höjd över mark 23 010 mm) och ST0105 (Z mark 50.0, 20 250 mm).
        after[4].zFas2 = "70.51";
        after[5].zFas2 = "70.25";
        CHECK(projectdb::setPoles(p, Stage::After, after).ok());
        checkAutoMatches(p);
        // Linhöjder för spannen runt ST0104 och ST0105 (radernas id 5 och 6) och topplinans Av för ST0104.
        CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(4, 5), lineheight::Part::Outer, "12.33").ok());
        CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(5, 6), lineheight::Part::Outer, "21.2").ok());
        CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(4, 5), lineheight::Part::Middle, "12.33").ok());
        CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(5, 6), lineheight::Part::Middle, "21.2").ok());
        CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(4, 5), lineheight::Part::Top, "22.63").ok());
        CHECK(projectdb::setSpanHeight(p, lineheight::spanKey(5, 6), lineheight::Part::Top, "31.17").ok());
        CHECK(projectdb::setTopAv(p, 5, "265.9332").ok());
        // Sammanslagningens gemensamma indata och indatat per stolpe för ST0104 och ST0105.
        CHECK(projectdb::setClashSettings(p, fullClashSettings()).ok());
        CHECK(projectdb::setClashPole(p, fullClashPole(5, "Portal")).ok());
        CHECK(projectdb::setClashPole(p, fullClashPole(6, "Portal")).ok());
        CHECK(publishNow(p));
        p.close();
    }
    CHECK(exists(path));
    CHECK(!exists(path + ".lock"));
}

} // namespace

int main()
{
    const std::string base = platform::pathToUtf8(
        fs::temp_directory_path() /
        platform::pathFromUtf8("kalkyl-test-projectdb åäö " + std::to_string(_getpid())));
    std::error_code ec;
    fs::remove_all(platform::pathFromUtf8(base), ec);
    g_share = join(base, "Projekt åäö");
    g_work = join(base, "arbete åäö");
    CHECK(platform::ensureDirectory(g_share).ok());
    CHECK(platform::ensureDirectory(g_work).ok());

    testWithExtension();
    testCreateAndOpen();
    testLocking();
    testOwnLockWait();
    testSnapshotPublish();
    testConflict();
    testBadFiles();
    testMissingAndCancelled();
    testCleanWorkDir();
    testSchemaTables();
    testMigrateFromV010();
    testMigrateFromV020();
    testMigrateFromV030();
    testMissingTablesRejected();
    testDocValues();
    testProjectKeys();
    testConductorCopies();
    testNormalSpanRoundTrip();
    testNormalSpanLinking();
    testNormalSpanRemove();
    testLineCalcKeys();
    testLineCalcRoundTrip();
    testLineCalcLinking();
    testLineCalcResolve();
    testLineCalcDetach();
    testLineCalcRemove();
    testPoleTableRoundTrip();
    testPolesAfterRoundTrip();
    testAutoSettingsRoundTrip();
    testCopyBeforeToAfter();
    testAutoCalcsSync();
    testAutoDormantLinks();
    testAutoGuards();
    testAutoIssue();
    testMigrateFromV040();
    testMigrateFromStep5();
    testMigrateFromStep6();
    testPoleImportRoundTrip();
    testPoleImportReplaced();
    testPoleImportUntouched();
    testPoleImportInvalid();
    testMigrateFromStep7();
    testMigrateFromStep8();
    testPoleZFas2();
    testMigrateFromStep9();
    testMigrateFromStep10();
    testMigrateFromStep11();
    testMigrateFromStep12();
    testMigrateFromStep13();
    testMigrateFromStep14();
    testPoleZMarkSource();
    testPoleMateLink();
    testLocalIceCalcs();
    testLocalIceFollowsRows();
    testLocalIceLinks();
    testLocalIceEvaluate();
    testClashSettings();
    testClashPoles();
    testClashFollowAfter();
    testClashSpans();
    testClashLines();
    testRowIds();
    testLineHeights();
    testLineHeightsFollowAfter();
    testReadOnlyWrites();
    testReadOnlyAutoCalcs();
    testInvalid();
    testPoleTableInvalid();
    testRevision();
    testProvProject();

    fs::remove_all(platform::pathFromUtf8(base), ec);
    if (g_failures == 0)
        std::cout << "projectdb: alla kontroller lyckades" << std::endl;
    else
        std::cerr << "projectdb: " << g_failures << " kontroller misslyckades" << std::endl;
    return g_failures == 0 ? 0 : 1;
}
