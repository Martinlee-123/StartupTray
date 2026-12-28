// Integration test compiled against the release code, never the test-signed EXE.
#define wWinMain UnusedMain
#include "main.cpp"
#undef wWinMain

int wmain(int argc, wchar_t** argv) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    using namespace st;
    if (argc != 4)
        return 1;
    if (!Installer::matches(argv[1], Installer::current()) ||
        Installer::matches(argv[1], Version::parse("v0.9.12-rc.1")) ||
        Installer::matches(argv[2], Installer::current()))
        return 2;
    puts("PASS MSI database product, version and upgrade family");
    if (!Installer::signer(argv[1]).empty() || !Installer::signer(argv[3]).empty())
        return 3;
    puts("PASS native trust check rejects both untrusted files");
    return 0;
}
