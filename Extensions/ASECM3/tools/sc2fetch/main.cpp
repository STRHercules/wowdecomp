// Reads files out of an installed StarCraft II (CASC, through CascLib). sc2_import_batch.py and Tools/ArcadeProp/sc2_house.py run it.
//   sc2fetch local:<StarCraft II folder> list <substring>       name<TAB>size per match
//   sc2fetch local:<StarCraft II folder> getmany <manifest>     manifest lines: <casc name><TAB><out file>
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include "CascLib.h"

static std::string lower(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static bool fetch(HANDLE storage, const std::string& name, const std::string& out) {
    HANDLE file = nullptr;
    if (!CascOpenFile(storage, name.c_str(), 0, CASC_OPEN_BY_NAME, &file)) return false;
    ULONGLONG size = 0;
    DWORD got = 0;
    bool ok = CascGetFileSize64(file, &size);
    std::vector<char> data((size_t)size);
    ok = ok && (!size || (CascReadFile(file, data.data(), (DWORD)size, &got) && got == size));
    CascCloseFile(file);
    if (!ok) return false;
    std::ofstream w(out, std::ios::binary);
    w.write(data.data(), got);
    return w.good();
}

int main(int argc, char** argv) {
    if (argc != 4 || strncmp(argv[1], "local:", 6)) return fprintf(stderr, "usage: sc2fetch local:<folder> list|getmany <arg>\n"), 2;
    HANDLE storage = nullptr;
    if (!CascOpenStorage(argv[1] + 6, 0, &storage)) return fprintf(stderr, "open failed %lu\n", GetLastError()), 1;
    int failed = 0;
    if (!strcmp(argv[2], "list")) {
        std::string needle = lower(argv[3]);
        CASC_FIND_DATA found;
        HANDLE h = CascFindFirstFile(storage, "*", &found, nullptr);
        if (h != INVALID_HANDLE_VALUE && h) {
            do
                if (lower(found.szFileName).find(needle) != std::string::npos)
                    printf("%s\t%llu\n", found.szFileName, (unsigned long long)found.FileSize);
            while (CascFindNextFile(h, &found));
            CascFindClose(h);
        }
    } else {
        std::ifstream manifest(argv[3]);
        for (std::string line; std::getline(manifest, line);) {
            size_t tab = line.find('\t');
            if (tab == std::string::npos) continue;
            std::string name = line.substr(0, tab), out = line.substr(tab + 1);
            bool ok = fetch(storage, name, out);
            printf(ok ? "ok\t%s\n" : "FAIL\t%s\n", ok ? out.c_str() : name.c_str());
            failed |= !ok;
        }
    }
    CascCloseStorage(storage);
    return failed;
}
