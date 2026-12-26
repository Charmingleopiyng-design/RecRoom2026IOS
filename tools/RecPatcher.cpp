#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <windows.h>

static std::string trim(std::string s) {
    auto is_ws = [](unsigned char c) { return std::isspace(c) != 0; };
    while (!s.empty() && is_ws((unsigned char)s.front())) s.erase(s.begin());
    while (!s.empty() && is_ws((unsigned char)s.back())) s.pop_back();
    return s;
}

static std::string clean_input(std::string s) {
    s = trim(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        s = s.substr(1, s.size() - 2);
        s = trim(s);
    }
    return s;
}

static std::string ask_line(const std::string &prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return clean_input(line);
}

static std::string quote_arg(const std::string &s) {
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') {
            out += "'";
        } else {
            out += c;
        }
    }
    out += "\"";
    return out;
}

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    std::cout << "========================================\n";
    std::cout << "  RecRoom iOS IPA Patcher\n";
    std::cout << "========================================\n\n";

    std::string build;
    while (true) {
        std::cout << "Step 1: Select the IPA build:\n";
        std::cout << "  1) 2026 build (2026032301)\n";
        std::cout << "  2) 2025 build (2025071801)\n";
        std::string choice = ask_line("Enter 1 or 2: ");
        if (choice == "1" || choice == "2026") { build = "2026"; break; }
        if (choice == "2" || choice == "2025") { build = "2025"; break; }
        std::cout << "Please enter 1 or 2.\n\n";
    }

    std::string ipa;
    while (true) {
        ipa = ask_line("\nIPA file path (drag and drop or paste): ");
        if (!ipa.empty()) break;
        std::cout << "IPA path is required.\n";
    }

    std::string bundle_id = ask_line("\nBundle ID (optional, press Enter to keep original): ");
    if (bundle_id.empty()) bundle_id = "-";

    std::string ns;
    while (true) {
        ns = ask_line("\nName server (e.g. ns.example.com): ");
        if (!ns.empty()) break;
        std::cout << "Name server is required.\n";
    }

    std::string photon = ask_line("\nPhoton host/URL (optional, press Enter to skip): ");
    if (photon.empty()) photon = "-";

    std::string tachyon_prompt = "\nTachyon key XML (Enter = default; paste your own key):  ";
    if (build == "2025") {
        tachyon_prompt = "\nTachyon public key XML (not used for 2025; press Enter to skip): ";
    }
    std::string tachyon = ask_line(tachyon_prompt);
    if (tachyon.empty()) tachyon = "-";

    if (tachyon.find('"') != std::string::npos) {
        std::cout << "\nTachyon XML must not contain double quotes. Remove them and run again.\n";
        std::cout << "Press Enter to exit...";
        std::string dummy;
        std::getline(std::cin, dummy);
        return 1;
    }

    char exe_buf[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, exe_buf, MAX_PATH);
    std::filesystem::path exe_dir = (n > 0 && n < MAX_PATH)
        ? std::filesystem::path(std::string(exe_buf, n)).parent_path()
        : std::filesystem::current_path();
    std::filesystem::path script = exe_dir / "recpatch.py";
    if (!std::filesystem::exists(script)) {
        std::cout << "\nERROR: recpatch.py was not found next to RecPatcher.exe:\n  " << script << "\n";
        std::cout << "Press Enter to exit...";
        std::string dummy;
        std::getline(std::cin, dummy);
        return 1;
    }

    std::string cmd = "python -u " + quote_arg(script.string()) + " " + build + " " +
                      quote_arg(ipa) + " " + quote_arg(ns) + " " +
                      quote_arg(photon) + " " + quote_arg(tachyon) + " " +
                      quote_arg(bundle_id);

    std::cout << "\nStarting patcher...\n\n";
    int rc = std::system(cmd.c_str());
    std::cout << "\nPatcher finished with exit code " << rc << ".\n";
    std::cout << "Press Enter to exit...";
    std::string dummy;
    std::getline(std::cin, dummy);
    return rc;
}
