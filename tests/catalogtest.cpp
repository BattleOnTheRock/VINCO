#include "catalog_logger.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <thread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace {
// A file as a virus scanner or a sync program holds it for a moment: nobody else may read or replace it.
struct Held {
    explicit Held(const std::filesystem::path& path)
        : handle(CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {}
    ~Held() { free(); }
    Held(const Held&) = delete;
    Held& operator=(const Held&) = delete;
    bool held() const { return handle != INVALID_HANDLE_VALUE; }
    void free() {
        if (held()) CloseHandle(handle);
        handle = INVALID_HANDLE_VALUE;
    }
    HANDLE handle;
};
std::string textOf(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
void put(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}
// The worker writes the lines of the log in the round in which it takes them: when LINE is in the file, every round before that one is over.
bool waitForLine(const std::filesystem::path& log, const std::string& line) {
    for (int i = 0; i < 1000; ++i) {
        if (textOf(log).find(line) != std::string::npos) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}
}  // namespace

int main() {
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);  // a fault ends the test with a number, not with a window
    const auto root = std::filesystem::temp_directory_path() / "VincoCatalogLoggerTest";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);
    std::filesystem::create_directories(root, ec);
    if (ec) {
        std::cerr << "cannot create test directory: " << ec.message() << '\n';
        return 2;
    }

    {
        std::ofstream names(root / "VINCO_ModelNames.tsv", std::ios::binary);
        names << "# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\n";
        names << "vehicle\tspawn_key64\t0x0123456789ABCDEF\tTest Sedan\n";
        names << "ped\tnative_hash32\t0x00001234\tLegacy Ped\n";
    }

    vhcatalog::CatalogLogger logger;
    if (!logger.Start(root)) return 3;
    if (logger.IsEnabled()) return 4; // Must start OFF.
    if (logger.Observe("vehicle", "native_hash32", 0x1234)) return 5; // OFF must reject scans.
    if (logger.Count() != 0) return 6;

    logger.SetEnabled(true);
    if (!logger.IsEnabled()) return 7;
    if (!logger.Observe("vehicle", "spawn_key64", 0x0123456789ABCDEFULL)) return 8;
    if (!logger.Observe("vehicle", "spawn_key64", 0x0123456789ABCDEFULL)) return 9;
    if (!logger.Observe("ped", "native_hash32", 0x1234)) return 10; // legacy import compatibility
    if (!logger.Observe("vehicle", "native_hash32", 0x1234)) return 11;
    // A later verified name replaces the fallback and creates a journal event.
    if (!logger.Observe("vehicle", "native_hash32", 0x1234, "Resolved Test Vehicle", "dictionary")) return 24;
    if (!logger.Observe("object", "spawn_key64", 0x0BADF00D12345678ULL)) return 25;

    auto records = logger.Snapshot();
    if (records.size() != 4) return 12; // entity type and ID width are part of the key.
    if (logger.Snapshot("vehicle").size() != 2) return 34;
    if (logger.Snapshot("ped").size() != 1) return 35;
    if (logger.Snapshot("object").size() != 1) return 36;
    if (!logger.Snapshot("missing").empty()) return 37;
    bool foundNamedVehicle = false;
    bool foundLegacyPed = false;
    bool foundLateName = false;
    bool foundFallbackName = false;
    for (const auto& r : records) {
        if (r.entity_type == "vehicle" && r.model_id_kind == "spawn_key64") {
            foundNamedVehicle = r.model_name == "Test Sedan" && r.observations == 2 &&
                                r.model_hash == "0x0123456789ABCDEF";
        }
        if (r.entity_type == "ped" && r.model_id_kind == "native_hash32") {
            foundLegacyPed = r.model_name == "Legacy Ped" && r.model_hash == "0x00001234";
        }
        if (r.entity_type == "vehicle" && r.model_id_kind == "native_hash32") {
            foundLateName = r.model_name == "Resolved Test Vehicle" && r.name_source == "dictionary";
        }
        if (r.entity_type == "object" && r.model_id_kind == "spawn_key64") {
            foundFallbackName = r.model_name == "Unresolved model 0x0BADF00D12345678" &&
                                r.name_source == "fallback-hash";
        }
    }
    if (!foundLegacyPed) return 21;
    if (!foundNamedVehicle) return 13;
    if (!foundLateName) return 26;
    if (!foundFallbackName) return 27;

    // Replacing the dictionary upgrades already persisted fallback records.
    {
        std::ofstream names(root / "VINCO_ModelNames.tsv", std::ios::binary | std::ios::app);
        names << "object\tspawn_key64\t0x0BADF00D12345678\tTest Street Prop\n";
    }
    if (!logger.ReloadNameMap()) return 32;
    bool upgradedOldProp = false;
    for (const auto& r : logger.Snapshot()) {
        if (r.entity_type == "object" && r.model_hash == "0x0BADF00D12345678")
            upgradedOldProp = r.model_name == "Test Street Prop" && r.name_source == "dictionary";
    }
    if (!upgradedOldProp || logger.ResolvedCount("object") != 1) return 33;

    logger.SetEnabled(false);
    if (logger.IsEnabled()) return 14;
    if (logger.Observe("object", "native_hash32", 0x9999)) return 15;
    if (!logger.Stop()) return 22;

    // A restart reloads the TSV snapshot and any JSONL-only discoveries.
    vhcatalog::CatalogLogger reloaded;
    if (!reloaded.Start(root)) return 19;
    if (reloaded.IsEnabled() || reloaded.Count() != 4) return 20;
    bool persistedLateName = false;
    bool persistedPropName = false;
    for (const auto& r : reloaded.Snapshot()) {
        if (r.model_name == "Resolved Test Vehicle" && r.name_source == "dictionary") persistedLateName = true;
        if (r.model_name == "Test Street Prop" && r.name_source == "dictionary") persistedPropName = true;
    }
    if (!persistedLateName || !persistedPropName) return 29;
    if (!reloaded.Stop()) return 23;

    const auto jsonl = root / "VINCO_Discoveries.jsonl";
    const auto catalog = root / "VINCO_Catalog.tsv";
    if (!std::filesystem::exists(jsonl) || !std::filesystem::exists(catalog)) return 16;
    std::ifstream in(jsonl, std::ios::binary);
    std::string contents((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (contents.find("\"model_name\":\"Test Sedan\"") == std::string::npos) return 17;
    if (contents.find("0x0123456789ABCDEF") == std::string::npos) return 18;
    if (contents.find("\"model_name\":\"Resolved Test Vehicle\"") == std::string::npos) return 30;
    if (contents.find("\"model_name\":\"Test Street Prop\"") == std::string::npos) return 31;

    // ---- 0.3.5: controlled library import, animal library, aux file, diagnostics, rotation ----
    const auto root2 = std::filesystem::temp_directory_path() / "VincoCatalogLoggerTest2";
    std::filesystem::remove_all(root2, ec);
    std::filesystem::create_directories(root2, ec);
    {
        std::string auxLoaded = "<not loaded>";
        std::string auxState = "candidate-state-v1";
        vhcatalog::CatalogLogger importer;
        {
            std::ofstream aux(root2 / "VINCO_Candidates.tsv", std::ios::binary);
            aux << "previous-candidates";
        }
        importer.SetAuxFile("VINCO_Candidates.tsv", [&](const std::string& text) { auxLoaded = text; },
                            [&] { return auxState; });
        if (!importer.Start(root2)) return 40;
        using R = vhcatalog::CatalogLogger::ImportResult;
        // Import works while the scanner is OFF (explicit user action) and never duplicates.
        if (importer.ImportRecord("animal", "spawn_key64", 0x00000000CAFEF00DULL, "", "", 4, "2026-01-01T00:00:00.000Z") != R::Added) return 41;
        if (importer.ImportRecord("animal", "spawn_key64", 0x00000000CAFEF00DULL, "Other Name", "dictionary", 9, "") != R::AlreadyPresent) return 42;
        if (importer.ImportRecord("ped", "spawn_key64", 0, "", "", 1, "") != R::Invalid) return 43;
        if (importer.ImportRecord("weapon", "spawn_key64", 0x55, "", "", 1, "") != R::Invalid) return 44;
        const auto animals = importer.Snapshot("animal");
        if (animals.size() != 1 || animals[0].model_name != "Unresolved model 0x00000000CAFEF00D" ||
            animals[0].observations != 4 || animals[0].first_seen_utc != "2026-01-01T00:00:00.000Z") return 45;
        if (!importer.Contains("animal", "spawn_key64", 0x00000000CAFEF00DULL)) return 46;
        if (importer.Contains("ped", "spawn_key64", 0x00000000CAFEF00DULL)) return 47;  // type is part of the key

        // ObserveExisting only updates counters of library models, never adds new ones.
        if (importer.ObserveExisting("animal", "spawn_key64", 0x00000000CAFEF00DULL)) return 48;  // OFF
        importer.SetEnabled(true);
        if (!importer.ObserveExisting("animal", "spawn_key64", 0x00000000CAFEF00DULL)) return 49;
        if (importer.ObserveExisting("ped", "spawn_key64", 0x1111ULL)) return 50;
        if (importer.Count() != 1 || importer.Snapshot("animal")[0].observations != 5) return 51;

        importer.QueueDiagnostic("scan #1 diagnostics line");
        for (size_t i = 0; i < vhcatalog::CatalogLogger::kMaxQueuedDiagnostics + 50; ++i) importer.QueueDiagnostic("flood");
        auxState = "candidate-state-v2";
        if (!importer.Stop()) return 52;
        if (auxLoaded != "previous-candidates") return 53;  // loaded on the worker
        std::ifstream aux(root2 / "VINCO_Candidates.tsv", std::ios::binary);
        std::string auxText((std::istreambuf_iterator<char>(aux)), std::istreambuf_iterator<char>());
        if (auxText != "candidate-state-v2") return 54;
        std::ifstream diag(root2 / "VINCO_Discovery.log", std::ios::binary);
        std::string diagText((std::istreambuf_iterator<char>(diag)), std::istreambuf_iterator<char>());
        if (diagText.find("scan #1 diagnostics line") == std::string::npos) return 55;
        // The queue is bounded: every queued line is either written or counted as dropped.
        size_t lines = 0;
        for (char c : diagText) lines += c == '\n';
        if (lines + importer.DroppedDiagnostics() != vhcatalog::CatalogLogger::kMaxQueuedDiagnostics + 51) return 56;
    }
    {
        // Reload keeps the imported animal model.
        vhcatalog::CatalogLogger reloaded2;
        if (!reloaded2.Start(root2)) return 57;
        if (reloaded2.Count("animal") != 1) return 58;
        reloaded2.Stop();
    }
    {
        // Journal rotation: an oversized journal is rotated after a successful snapshot,
        // and the snapshot still restores every model.
        {
            std::ofstream big(root2 / "VINCO_Discoveries.jsonl", std::ios::binary | std::ios::app);
            const std::string filler(1024, 'x');
            for (uint64_t written = 0; written <= vhcatalog::CatalogLogger::kJournalLimit; written += filler.size() + 1)
                big << filler << '\n';
        }
        vhcatalog::CatalogLogger rotating;
        if (!rotating.Start(root2)) return 59;
        rotating.RequestFlush();
        if (!rotating.Stop()) return 60;
        if (!std::filesystem::exists(root2 / "VINCO_Discoveries.1.jsonl")) return 61;
        if (std::filesystem::exists(root2 / "VINCO_Discoveries.jsonl") &&
            std::filesystem::file_size(root2 / "VINCO_Discoveries.jsonl") >= vhcatalog::CatalogLogger::kJournalLimit) return 62;
        vhcatalog::CatalogLogger afterRotation;
        if (!afterRotation.Start(root2) || afterRotation.Count("animal") != 1) return 63;
        afterRotation.Stop();
    }
    std::filesystem::remove_all(root2, ec);

    // User names, dictionary class column, traits (0.3.6 naming).
    const auto root3 = std::filesystem::temp_directory_path() / "VincoCatalogNamesTest";
    std::filesystem::remove_all(root3, ec);
    std::filesystem::create_directories(root3, ec);
    const std::string dictionary =
        "# entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tclass\n"
        "vehicle\tspawn_key64\t0x1111111111111111\tDict Coupe\tsports\n"
        "vehicle\tspawn_key64\t0x2222222222222222\tDict Van\n"           // 4 columns: still valid
        "ped\tspawn_key64\t0x3333333333333333\tDict Jogger\tBad Class!\n";  // invalid class token ignored
    {
        std::ofstream names(root3 / "VINCO_ModelNames.tsv", std::ios::binary);
        names << dictionary;
    }
    using NR = vhcatalog::CatalogLogger::NameResult;
    {
        vhcatalog::CatalogLogger named;
        if (named.SetUserName("vehicle", "spawn_key64", 0x1111111111111111ULL, "x", "") != NR::NotRunning) return 70;
        if (!named.Start(root3)) return 71;
        if (named.ImportRecord("vehicle", "spawn_key64", 0x1111111111111111ULL, {}, {}, 3, {}) !=
            vhcatalog::CatalogLogger::ImportResult::Added) return 72;
        if (named.ImportRecord("ped", "spawn_key64", 0x4444444444444444ULL, "Provided Ped", "candidate-import", 1, {}) !=
            vhcatalog::CatalogLogger::ImportResult::Added) return 73;
        // A candidate recorded before the dictionary knew it carries the fallback text: the import
        // must take the dictionary name, not the stale "Unresolved model 0x..." (in-game bug 2026-12-08).
        if (named.ImportRecord("vehicle", "spawn_key64", 0x2222222222222222ULL, "Unresolved model 0x2222222222222222",
                               "fallback-hash", 2, {}) != vhcatalog::CatalogLogger::ImportResult::Added) return 109;
        {
            bool upgraded = false;
            for (const auto& r : named.Snapshot("vehicle"))
                if (r.model_hash == "0x2222222222222222")
                    upgraded = r.model_name == "Dict Van" && r.name_source == "dictionary";
            if (!upgraded) return 110;
        }
        // Dictionary name and class column.
        auto d = named.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL);
        if (d.name != "Dict Coupe" || d.source != "dictionary" || d.modelClass != "sports" || !d.inLibrary) return 74;
        d = named.Describe("vehicle", "spawn_key64", 0x2222222222222222ULL);
        if (d.name != "Dict Van" || !d.modelClass.empty() || !d.inLibrary) return 75;  // imported above (109)
        if (!named.Describe("ped", "spawn_key64", 0x3333333333333333ULL).modelClass.empty()) return 76;
        d = named.Describe("animal", "spawn_key64", 0x5555555555555555ULL);
        if (d.name != "Unresolved model 0x5555555555555555" || d.source != "fallback-hash") return 77;
        // Validation: unknown class, unknown type, zero key, reserved fallback text.
        if (named.SetUserName("vehicle", "spawn_key64", 0x1111111111111111ULL, "Name", "spaceship") != NR::Invalid) return 78;
        if (named.SetUserName("player", "spawn_key64", 0x1111111111111111ULL, "Name", "") != NR::Invalid) return 79;
        if (named.SetUserName("vehicle", "spawn_key64", 0, "Name", "") != NR::Invalid) return 80;
        if (named.SetUserName("vehicle", "spawn_key64", 1, "Unresolved model 0x1", "") != NR::Invalid) return 81;
        // A user name wins in the display; control characters are cleaned, UTF-8 kept.
        if (named.SetUserName("vehicle", "spawn_key64", 0x1111111111111111ULL, "  Coup\xC3\xA9  wei\xC3\x9F\t\tHeckspoiler ",
                              "super") != NR::Saved) return 82;
        d = named.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL);
        if (d.name != "Coup\xC3\xA9 wei\xC3\x9F Heckspoiler" || d.source != "user" || d.modelClass != "super" ||
            d.dictionaryName != "Dict Coupe") return 83;
        // Names of models that are not in a library yet (candidates) are allowed.
        if (named.SetUserName("animal", "spawn_key64", 0x5555555555555555ULL, "Pelican", "bird") != NR::Saved) return 84;
        // A record name that is not from the dictionary is shown when there is no user name.
        d = named.Describe("ped", "spawn_key64", 0x4444444444444444ULL);
        if (d.name != "Provided Ped" || d.source != "candidate-import") return 85;
        // Class only: the display name stays the record/dictionary name.
        if (named.SetUserName("ped", "spawn_key64", 0x4444444444444444ULL, "", "police") != NR::Saved) return 86;
        d = named.Describe("ped", "spawn_key64", 0x4444444444444444ULL);
        if (d.name != "Provided Ped" || d.modelClass != "police") return 87;
        // Length cap never splits a UTF-8 sequence.
        std::string longName(63, 'a');
        longName += "\xC3\xA9xyz";  // byte 64 would be inside the two-byte sequence
        if (named.SetUserName("object", "spawn_key64", 0x6666666666666666ULL, longName, "") != NR::Saved) return 88;
        if (named.Describe("object", "spawn_key64", 0x6666666666666666ULL).name != std::string(63, 'a')) return 89;
        // Traits.
        if (!named.SetTraits("vehicle", "spawn_key64", 0x1111111111111111ULL, "Vehicle \xC2\xB7 2 seats")) return 90;
        if (named.SetTraits("vehicle", "spawn_key64", 0x1111111111111111ULL, "Vehicle \xC2\xB7 2 seats")) return 91;  // unchanged
        if (named.SetTraits("vehicle", "spawn_key64", 0x1111111111111111ULL, " \t ")) return 92;  // empty after cleaning
        if (!named.HasTraits("vehicle", "spawn_key64", 0x1111111111111111ULL)) return 93;
        // Snapshot carries the display fields; ResolvedCount counts user names.
        bool sawUser = false;
        for (const auto& r : named.Snapshot("vehicle"))
            if (r.model_hash == "0x1111111111111111")
                sawUser = r.user_name == "Coup\xC3\xA9 wei\xC3\x9F Heckspoiler" && r.model_class == "super" &&
                          r.traits == "Vehicle \xC2\xB7 2 seats" && r.model_name == "Dict Coupe";
        if (!sawUser) return 94;
        if (!named.Stop()) return 95;
    }
    {
        // Persistence: user names and traits survive a restart; the dictionary file is untouched and the
        // catalog keeps the dictionary name (the user name is display-only).
        auto readAll = [](const std::filesystem::path& path) {  // closed again before the logger rewrites files
            std::ifstream in(path, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        };
        if (readAll(root3 / "VINCO_ModelNames.tsv") != dictionary) return 96;
        const std::string catalogText = readAll(root3 / "VINCO_Catalog.tsv");
        if (catalogText.find("Heckspoiler") != std::string::npos || catalogText.find("Dict Coupe") == std::string::npos)
            return 97;
        vhcatalog::CatalogLogger again;
        if (!again.Start(root3)) return 98;
        auto d = again.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL);
        if (d.name != "Coup\xC3\xA9 wei\xC3\x9F Heckspoiler" || d.modelClass != "super" || d.traits != "Vehicle \xC2\xB7 2 seats")
            return 99;
        if (again.Describe("animal", "spawn_key64", 0x5555555555555555ULL).name != "Pelican") return 100;
        if (again.ResolvedCount("vehicle") != 2) return 101;  // Dict Coupe (user name) + Dict Van (test 109)
        // Clearing name and class removes the entry; the dictionary name is shown again.
        if (again.SetUserName("vehicle", "spawn_key64", 0x1111111111111111ULL, "", "") != NR::Cleared) return 102;
        d = again.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL);
        if (d.name != "Dict Coupe" || d.source != "dictionary" || d.modelClass != "sports") return 103;
        if (!again.Stop()) return 104;
        vhcatalog::CatalogLogger third;
        if (!third.Start(root3)) return 105;
        if (third.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL).source != "dictionary") return 106;
        if (third.Describe("animal", "spawn_key64", 0x5555555555555555ULL).name != "Pelican") return 107;
        third.Stop();
    }
    if (vhcatalog::CatalogLogger::ClassOptions("vehicle").empty() || !vhcatalog::CatalogLogger::ClassOptions("player").empty())
        return 108;
    std::filesystem::remove_all(root3, ec);

    // The base library that comes with the menu (2026-12-22): there at once, never written into the player's own file, and a model
    // of it counts as the player's from the first sighting on.
    const auto root4 = std::filesystem::temp_directory_path() / "VincoCatalogBaseTest";
    std::filesystem::remove_all(root4, ec);
    std::filesystem::create_directories(root4, ec);
    {
        std::ofstream base(root4 / "VINCO_BaseCatalog.tsv", std::ios::binary);
        base << "# note\nvehicle\tspawn_key64\t0x1111111111111111\tBase Coupe\tVehicle, 2 seats\nobject\tspawn_key64\t0x2222222222222222\tbase_box\t\n"
                "player\tspawn_key64\t0x3333333333333333\tplayer_x\t\nvehicle\tnative_hash32\t0x00001234\told\t\nbroken\n"
                "ped\tspawn_key64\t0x4444444444444444\tUnresolved model 0x4444444444444444\tHuman\n"
                "animal\tspawn_key64\t0x5555555555555555\t\tDog\nobject\tspawn_key64\t0x6666666666666666\t\t\n";  // as the table is today: no names
        std::ofstream names(root4 / "VINCO_ModelNames.tsv", std::ios::binary);
        names << "ped\tspawn_key64\t0x4444444444444444\ta_m_y_named\nanimal\tspawn_key64\t0x5555555555555555\tPuma (crb_puma)\twild\n";
    }
    const auto own = [&] {
        std::ifstream in(root4 / "VINCO_Catalog.tsv", std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    {
        vhcatalog::CatalogLogger b;
        if (!b.Start(root4) || b.Count() != 5) return 110;
        if (!b.Contains("vehicle", "spawn_key64", 0x1111111111111111ULL) || b.Contains("vehicle", "native_hash32", 0x1234)) return 111;
        if (b.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL).traits != "Vehicle, 2 seats") return 112;
        if (b.Describe("ped", "spawn_key64", 0x4444444444444444ULL).name != "a_m_y_named") return 113;
        const auto beast = b.Describe("animal", "spawn_key64", 0x5555555555555555ULL), box = b.Describe("object", "spawn_key64", 0x6666666666666666ULL);
        if (beast.name != "Puma (crb_puma)" || beast.source != "dictionary" || beast.traits != "Dog") return 122;
        if (box.name != "Unresolved model 0x6666666666666666" || box.source != "fallback-hash") return 123;
        b.SetEnabled(true);
        if (!b.ObserveExisting("object", "spawn_key64", 0x2222222222222222ULL)) return 114;
        if (b.ImportRecord("vehicle", "spawn_key64", 0x1111111111111111ULL, "x", "user", 1, "") != vhcatalog::CatalogLogger::ImportResult::AlreadyPresent) return 115;
        if (!b.Stop()) return 116;
        if (own().find("base_box") == std::string::npos || own().find("Base Coupe") != std::string::npos) return 117;
    }
    {
        vhcatalog::CatalogLogger b;
        if (!b.Start(root4) || b.Count() != 5) return 118;
        for (const auto& r : b.Snapshot("object")) if (r.model_hash == "0x2222222222222222" && (r.observations != 1 || r.first_seen_utc.empty())) return 119;
        for (const auto& r : b.Snapshot("object")) if (r.model_hash == "0x6666666666666666" && r.observations != 0) return 124;
        for (const auto& r : b.Snapshot("vehicle")) if (r.observations != 0 || !r.first_seen_utc.empty()) return 120;
        if (!b.Stop()) return 121;
    }
    std::filesystem::remove_all(root4, ec);

    // A line of the journal: every escape its writer knows, one that nobody knows, half a line, and a \\u far up.
    {
        std::filesystem::create_directories(root4, ec);
        {
            std::ofstream j(root4 / "VINCO_Discoveries.jsonl", std::ios::binary);
            const auto line = [&](int n, const std::string& name) {
                j << "{\"entity_type\":\"object\",\"model_id_kind\":\"spawn_key64\",\"model_hash\":\"0x00000000000000A" << n << "\",\"model_name\":\"" << name
                  << "\",\"name_source\":\"dictionary\",\"first_seen_utc\":\"2026-12-01T00:00:00.000Z\",\"last_seen_utc\":\"2026-12-01T00:00:00.000Z\",\"observations\":1}\n";
            };
            line(1, R"(a \"box\" \\ \/ \t\u0041\u00e9 )" "Caf\xC3\xA9");
            line(2, R"(bad \x escape)");
            line(3, R"(bad \u12 end)");
            j << "{\"entity_type\":\"object\",\"model_id_kind\":\"spawn_key64\",\"model_hash\":\"0x00000000000000A4\",\"model_name\":\"half a li";
        }
        vhcatalog::CatalogLogger b;
        if (!b.Start(root4)) return 122;
        const auto seen = b.Snapshot("object");
        if (seen.size() != 1 || seen[0].model_name != "a \"box\" \\ / \tA? Caf\xC3\xA9") return 123;
        b.SetEnabled(true);
        if (!b.ObserveExisting("object", "spawn_key64", 0xA1)) return 124;
        if (!b.Stop()) return 125;
        if (own().find("a \"box\" \\\\ / \\tA? Caf\xC3\xA9\t") == std::string::npos) return 126;  // the tab stays a sign in its cell
        for (const auto& f : std::filesystem::directory_iterator(root4, ec))
            if (f.path().extension() == ".part" || f.path().extension() == ".tmp") return 127;
        vhcatalog::CatalogLogger c;  // what was written is read back
        if (!c.Start(root4) || c.Snapshot("object").size() != 1 || c.Snapshot("object")[0].model_name != seen[0].model_name) return 128;
        c.Stop();
    }
    std::filesystem::remove_all(root4, ec);
    using vhcatalog::CatalogLogger;
    if (CatalogLogger::SanitizeText("  a\t\n b\x7F ", 64) != "a b" || CatalogLogger::SanitizeText("Caf\xC3\xA9", 64) != "Caf\xC3\xA9") return 129;
    if (CatalogLogger::SanitizeText("Caf\xC3\xA9", 4) != "Caf" || CatalogLogger::SanitizeText("abc def", 4) != "abc") return 130;

    if (CatalogLogger::FormatHash("spawn_key64", 0x1234) != "0x0000000000001234" || CatalogLogger::FormatHash("spawn_key64", 0xFEDCBA9876543210ULL) != "0xFEDCBA9876543210") return 131;
    if (CatalogLogger::FormatHash("native_hash32", 0x1ABCDEF12ULL) != "0xABCDEF12" || CatalogLogger::FormatHash("native_hash32", 0xab) != "0x000000AB") return 132;

    // A file of the player that is there at the start but cannot be read (a virus scanner, a sync program) is no empty file: what is in
    // it stays, and what the player does meanwhile comes on top once it can be read.
    const std::string kNames = "# entity_type\tmodel_id_kind\tmodel_hash\tuser_name\tclass\n"
                               "vehicle\tspawn_key64\t0x1111111111111111\tOld Name\tsports\n"
                               "vehicle\tspawn_key64\t0x3333333333333333\tGoes Away\t\n";
    const std::string kTraits = "# entity_type\tmodel_id_kind\tmodel_hash\ttraits\nvehicle\tspawn_key64\t0x1111111111111111\tVehicle, 2 seats\n";
    const std::string kCatalog = "entity_type\tmodel_id_kind\tmodel_hash\tmodel_name\tname_source\tfirst_seen_utc\tlast_seen_utc\tobservations\n"
                                 "vehicle\tspawn_key64\t0x1111111111111111\tOld Car\tdictionary\t2026-12-01T00:00:00.000Z\t2026-12-02T00:00:00.000Z\t7\n";
    const auto root5 = std::filesystem::temp_directory_path() / "VincoCatalogHeldTest";
    std::filesystem::remove_all(root5, ec);
    std::filesystem::create_directories(root5, ec);
    {
        put(root5 / "VINCO_UserNames.tsv", kNames);
        put(root5 / "VINCO_ModelTraits.tsv", kTraits);
        put(root5 / "VINCO_Catalog.tsv", kCatalog);
        put(root5 / "VINCO_Candidates.tsv", "kept");
        Held names(root5 / "VINCO_UserNames.tsv"), traits(root5 / "VINCO_ModelTraits.tsv"), models(root5 / "VINCO_Catalog.tsv"), candidates(root5 / "VINCO_Candidates.tsv");
        if (!names.held() || !traits.held() || !models.held() || !candidates.held()) return 140;
        std::string store;  // the candidates as the menu has them
        std::atomic<int> loads{0};
        CatalogLogger held;
        held.SetAuxFile("VINCO_Candidates.tsv", [&](const std::string& text) { store = text, ++loads; }, [&] { return store + "+new"; });
        if (!held.Start(root5)) return 141;
        if (held.Count() != 0 || held.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL).source == "user") return 142;  // nothing could be read
        if (held.SetUserName("vehicle", "spawn_key64", 0x3333333333333333ULL, "", "") != NR::Cleared) return 143;  // taken away while nobody knew it
        held.QueueDiagnostic("the worker has looked at every file");
        if (!waitForLine(root5 / "VINCO_Discovery.log", "the worker has looked at every file")) return 144;
        names.free(), traits.free(), models.free(), candidates.free();
        if (held.SetUserName("vehicle", "spawn_key64", 0x2222222222222222ULL, "New Name", "") != NR::Saved) return 145;
        if (!held.SetTraits("vehicle", "spawn_key64", 0x2222222222222222ULL, "Vehicle, 4 seats")) return 146;
        if (held.ImportRecord("vehicle", "spawn_key64", 0x2222222222222222ULL, "New Car", "candidate-import", 1, {}) != CatalogLogger::ImportResult::Added) return 147;
        if (!held.Stop()) return 148;
        if (loads != 1 || textOf(root5 / "VINCO_Candidates.tsv") != "kept+new") return 149;
    }
    {
        CatalogLogger after;
        if (!after.Start(root5)) return 150;
        auto d = after.Describe("vehicle", "spawn_key64", 0x1111111111111111ULL);
        if (d.userName != "Old Name" || d.modelClass != "sports" || d.traits != "Vehicle, 2 seats" || !d.inLibrary) return 151;
        d = after.Describe("vehicle", "spawn_key64", 0x2222222222222222ULL);
        if (d.userName != "New Name" || d.traits != "Vehicle, 4 seats" || !d.inLibrary) return 152;
        if (!after.Describe("vehicle", "spawn_key64", 0x3333333333333333ULL).userName.empty()) return 153;  // what the player took away stays away
        bool old = false;
        for (const auto& r : after.Snapshot("vehicle"))
            if (r.model_hash == "0x1111111111111111") old = r.model_name == "Old Car" && r.observations == 7 && r.first_seen_utc == "2026-12-01T00:00:00.000Z";
        if (!old || after.Count() != 2) return 154;
        after.Stop();
    }
    {
        // Held to the end: the file is as it was, and Stop says that not everything is on the disk.
        put(root5 / "VINCO_UserNames.tsv", kNames);
        Held names(root5 / "VINCO_UserNames.tsv");
        CatalogLogger held;
        if (!names.held() || !held.Start(root5)) return 155;
        if (held.SetUserName("vehicle", "spawn_key64", 0x2222222222222222ULL, "Never Written", "") != NR::Saved) return 156;
        if (held.Stop()) return 157;
        names.free();
        if (textOf(root5 / "VINCO_UserNames.tsv") != kNames) return 158;
    }
    std::filesystem::remove_all(root5, ec);

    // With the scanner off a line for the log is a line for the log: the catalogue and the candidates are not written again for each.
    const auto root6 = std::filesystem::temp_directory_path() / "VincoCatalogQuietTest";
    std::filesystem::remove_all(root6, ec);
    std::filesystem::create_directories(root6, ec);
    {
        std::atomic<int> saves{0};
        CatalogLogger quiet;
        quiet.SetAuxFile("VINCO_Candidates.tsv", {}, [&] { return ++saves, std::string("candidates"); });
        if (!quiet.Start(root6)) return 160;
        quiet.QueueDiagnostic("first line");
        if (!waitForLine(root6 / "VINCO_Discovery.log", "first line")) return 161;
        quiet.QueueDiagnostic("second line");
        if (!waitForLine(root6 / "VINCO_Discovery.log", "second line")) return 162;  // the round of the first line is over now
        if (saves != 0 || std::filesystem::exists(root6 / "VINCO_Catalog.tsv") || std::filesystem::exists(root6 / "VINCO_Candidates.tsv")) return 163;
        if (!quiet.Stop() || saves != 1 || textOf(root6 / "VINCO_Candidates.tsv") != "candidates") return 164;
    }
    std::filesystem::remove_all(root6, ec);

    // The worker lives through a fault of a round (no memory for the copy, a part that throws): what it had in its hands is written later.
    const auto root7 = std::filesystem::temp_directory_path() / "VincoCatalogFaultTest";
    std::filesystem::remove_all(root7, ec);
    std::filesystem::create_directories(root7, ec);
    {
        std::atomic<bool> thrown{false};
        CatalogLogger faulty;
        faulty.SetAuxFile("VINCO_Candidates.tsv", {}, [&]() -> std::string {
            if (!thrown.exchange(true)) throw std::runtime_error("no memory for the candidates");
            return "candidates";
        });
        if (!faulty.Start(root7)) return 170;
        if (faulty.ImportRecord("animal", "spawn_key64", 0x00000000CAFEF00DULL, "Pelican", "candidate-import", 1, {}) != CatalogLogger::ImportResult::Added) return 171;
        for (int i = 0; i < 1000 && !thrown; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (!thrown) return 172;
        if (!faulty.Stop()) return 173;
        CatalogLogger after;
        if (!after.Start(root7) || after.Count("animal") != 1 || textOf(root7 / "VINCO_Candidates.tsv") != "candidates") return 174;
        after.Stop();
    }
    std::filesystem::remove_all(root7, ec);

    std::cout << "catalogtest PASS: OFF gating, semantic/fallback names, late dictionary reload, 64-bit keys, dedupe, legacy import, persistence and Stop status; "
                 "controlled import (no duplicate/overwrite), animal library, ObserveExisting, candidate aux file on worker, "
                 "bounded diagnostics log, journal rotation; user names (display-only, persisted, cleared), "
                 "dictionary class column, name sanitizing, traits, escapes of the journal; "
                 "files held at the start stay whole, no snapshot for a log line, a fault in a round of the worker\n";
    std::filesystem::remove_all(root, ec);
    return 0;
}
