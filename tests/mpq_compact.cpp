// SPDX-License-Identifier: GPL-3.0-or-later
// Verify StormLib read-only file-table sizing and hash-table compaction:
//  - Clean read-only classic MPQs size pFileTable to dwBlockTableSize rather than
//    dwHashTableSize and compact sparse hash tables while preserving lookups,
//    multi-locale resolution, and missing-file queries.
//  - Writable opens preserve full table capacities and allow adding new files.
#include <StormLib.h>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

static void check(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
}

static std::string read_all(HANDLE archive, const char* name) {
    HANDLE file = nullptr;
    check(SFileOpenFileEx(archive, name, 0, &file), "SFileOpenFileEx failed");
    const DWORD size = SFileGetFileSize(file, nullptr);
    std::string out(size, '\0');
    DWORD got = 0;
    const bool ok = size == 0 || (SFileReadFile(file, out.data(), size, &got, nullptr) && got == size);
    SFileCloseFile(file);
    check(ok, "SFileReadFile failed");
    return out;
}

int main(int argc, char** argv) try {
    check(argc == 2, "usage: d2-mpq-compact-test <temp-mpq-path>");
    const std::filesystem::path path(argv[1]);
    std::filesystem::remove(path);

    // 1. Create a sparse classic MPQ v1 with 8192 hash slots and only 12 files
    //    (including two locales for the same path).
    HANDLE archive = nullptr;
    HANDLE file = nullptr;
    check(SFileCreateArchive(path.c_str(), MPQ_CREATE_ARCHIVE_V1, 8192, &archive), "SFileCreateArchive failed");
    const DWORD created_hash_size = reinterpret_cast<const TMPQArchive*>(archive)->pHeader->dwHashTableSize;
    check(created_hash_size >= 8192, "expected sparse hash table >= 8192");
    for (int i = 0; i < 10; ++i) {
        const std::string name = "data\\global\\entry_" + std::to_string(i) + ".bin";
        const std::string payload = "payload-for-entry-" + std::to_string(i) + "-verified";
        check(SFileCreateFile(archive, name.c_str(), 0, DWORD(payload.size()), 0, MPQ_FILE_COMPRESS, &file),
              "SFileCreateFile failed");
        check(SFileWriteFile(file, payload.data(), DWORD(payload.size()), MPQ_COMPRESSION_ZLIB), "SFileWriteFile failed");
        check(SFileFinishFile(file), "SFileFinishFile failed");
    }
    // Add two locales (neutral 0 and EN-US 1033) for the same filename.
    {
        const std::string neutral = "neutral-locale-bytes";
        const std::string enus = "enus-locale-bytes";
        check(SFileCreateFile(archive, "data\\local\\localized.txt", 0, DWORD(neutral.size()), 0, 0, &file),
              "create neutral failed");
        check(SFileWriteFile(file, neutral.data(), DWORD(neutral.size()), 0) && SFileFinishFile(file),
              "write neutral failed");
        check(SFileCreateFile(archive, "data\\local\\localized.txt", 0, DWORD(enus.size()), 1033, 0, &file),
              "create en-US failed");
        check(SFileWriteFile(file, enus.data(), DWORD(enus.size()), 0) && SFileFinishFile(file),
              "write en-US failed");
    }
    check(SFileCloseArchive(archive), "SFileCloseArchive (create) failed");

    // 2. Open read-only (as the port does) and verify compacted tables + exact reads.
    check(SFileOpenArchive(path.c_str(), 0,
                           MPQ_OPEN_READ_ONLY | STREAM_FLAG_READ_ONLY | MPQ_OPEN_NO_LISTFILE | MPQ_OPEN_NO_ATTRIBUTES,
                           &archive),
          "SFileOpenArchive (read-only) failed");
    const auto* ha = reinterpret_cast<const TMPQArchive*>(archive);
    check(ha->dwFileTableSize == ha->pHeader->dwBlockTableSize, "pFileTable should match dwBlockTableSize");
    check(ha->dwFileTableSize < 64, "pFileTable should not reserve 8192 entries");
    check((ha->dwFlags & MPQ_FLAG_COMPACT_HASH_TABLE) != 0, "compact hash flag should be set");
    check(ha->pHeader->dwHashTableSize <= 64, "hash table should compact from 8192 to <= 64");

    for (int i = 0; i < 10; ++i) {
        const std::string name = "data\\global\\entry_" + std::to_string(i) + ".bin";
        const std::string expected = "payload-for-entry-" + std::to_string(i) + "-verified";
        check(SFileHasFile(archive, name.c_str()), "SFileHasFile missed existing entry");
        check(read_all(archive, name.c_str()) == expected, "payload mismatch on compacted hash table");
    }
    check(!SFileHasFile(archive, "data\\global\\does_not_exist.bin"), "missing file reported present");

    SFileSetLocale(0);
    check(read_all(archive, "data\\local\\localized.txt") == "neutral-locale-bytes", "neutral locale mismatch");
    SFileSetLocale(1033);
    check(read_all(archive, "data\\local\\localized.txt") == "enus-locale-bytes", "en-US locale mismatch");
    SFileSetLocale(0);
    check(SFileCloseArchive(archive), "SFileCloseArchive (read-only) failed");

    // 3. Open writable and verify full hash table + ability to append a new file.
    check(SFileOpenArchive(path.c_str(), 0, 0, &archive), "SFileOpenArchive (writable) failed");
    ha = reinterpret_cast<const TMPQArchive*>(archive);
    check((ha->dwFlags & MPQ_FLAG_COMPACT_HASH_TABLE) == 0, "writable archive must not compact hash table");
    check(ha->pHeader->dwHashTableSize == created_hash_size, "writable archive must keep original hash table size");
    {
        const std::string extra = "added-after-writable-reopen";
        check(SFileCreateFile(archive, "data\\global\\extra.bin", 0, DWORD(extra.size()), 0, 0, &file),
              "SFileCreateFile on writable reopen failed");
        check(SFileWriteFile(file, extra.data(), DWORD(extra.size()), 0) && SFileFinishFile(file),
              "write extra failed");
    }
    check(SFileCloseArchive(archive), "SFileCloseArchive (writable) failed");

    // 4. Re-open read-only and confirm newly added file is visible.
    check(SFileOpenArchive(path.c_str(), 0,
                           MPQ_OPEN_READ_ONLY | STREAM_FLAG_READ_ONLY | MPQ_OPEN_NO_LISTFILE | MPQ_OPEN_NO_ATTRIBUTES,
                           &archive),
          "SFileOpenArchive (read-only 2) failed");
    check(read_all(archive, "data\\global\\extra.bin") == "added-after-writable-reopen", "extra payload mismatch");
    check(SFileCloseArchive(archive), "SFileCloseArchive (read-only 2) failed");

    std::filesystem::remove(path);
    std::puts("PASS: StormLib read-only file-table sizing and hash-table compaction");
    return 0;
} catch (const std::exception& e) {
    std::fprintf(stderr, "FAIL: %s\n", e.what());
    return 1;
}
