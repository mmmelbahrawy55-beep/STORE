#include "interface.h"
#include <iostream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

int main(int argc, char** argv) {
    using namespace stockflow;
    if (argc == 2 && std::string(argv[1]) == "--version") {
        std::cout << "StockFlow 2.2\n";
        return 0;
    }
    try {
#ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
#endif
        bool cli = false, open = false, presentation = false;
        std::string directory, shop = "demo";
        int port = -1;
        for (int i = 1; i < argc; ++i) {
            const std::string arg = argv[i];
            if (arg == "--console") cli = true;
            else if (arg == "--open") open = true;
            else if (arg == "--presentation") presentation = true;
            else if (arg == "--data" && i + 1 < argc) directory = argv[++i];
            else if (arg == "--shop" && i + 1 < argc) shop = argv[++i];
            else if (arg == "--port" && i + 1 < argc) {
                port = static_cast<int>(decimalInteger(argv[++i], 65535));
                if (port == 0) throw RuleError("Port must be positive.");
            } else throw RuleError("Use --open, --presentation, --console, --shop real|demo, --data DIR or --port NUMBER.");
        }
        if (presentation) {
            directory = Repository::newPresentationDirectory(directory.empty() ? "sessions" : directory);
            std::cout << "Presentation data: " << directory << std::endl;
        } else if (directory.empty()) directory = "data";
        Repository repo(directory);
        if (cli) {
            repo.read(shop);
            console(repo, shop);
        } else {
            if (port == -1) port = presentation ? 0 : 8765;
            serve(repo, port, open || presentation, presentation);
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
