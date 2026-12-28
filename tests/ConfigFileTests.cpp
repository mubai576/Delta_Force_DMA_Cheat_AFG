#include "../Function/ConfigFile.h"
#include "../Function/LoggerConfig.h"

#include <iostream>
#include <iterator>
#include <vector>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void TestParsing() {
    std::istringstream input("\xEF\xBB\xBF  1\n; comment\n\t# comment\ninvalid\n"
                             "99999999999999999\n\n2");
    std::vector<int> parsed;
    const bool complete = config_file::ReadLines(input, [&](const std::string& line) {
        parsed.push_back(std::stoi(line));
    });
    Require(!complete && parsed == std::vector<int>{1, 2}, "bad number aborted later entries");
    std::istringstream binary(std::string("3") + '\0' + "4\n5\n");
    parsed.clear();
    const bool validText = config_file::ReadLines(binary, [&](const std::string& line) {
        parsed.push_back(std::stoi(line));
    });
    Require(!validText && parsed == std::vector<int>{5}, "embedded NUL applied a partial setting");
    Require(config_file::ParseFloat(" 1.25 \r") == 1.25f, "float value changed");
    for (const auto* text : {"NaN", "inf", "-inf", "", "1.0x", "1e400"}) {
        std::istringstream bad(std::string("size=") + text);
        float number = 7.0f;
        const bool ok = config_file::ReadLines(bad, [&](const std::string& line) {
            number = config_file::ParseFloat(line.substr(5));
        });
        Require(!ok && number == 7.0f, "invalid float modified the setting");
    }
    std::istringstream legacy(std::string("\xD6\xD0\xCE\xC4") + "=123\n");
    std::string legacy_key;
    Require(config_file::ReadLines(legacy, [&](const std::string& line) {
        legacy_key = line.substr(0, line.find('='));
    }), "legacy GBK config rejected");
    Require(legacy_key == "中文", "legacy GBK config was not converted to UTF-8");
    float rgba[4]{};
    config_file::ParseList("0, 0.25, 0.5, 1", rgba);
    Require(rgba[1] == 0.25f && rgba[3] == 1.0f, "valid list not applied");
    std::istringstream invalid("1,0\n1,0,1,z\n1;0;1;0\n1,0,1,0,1\n");
    Require(!config_file::ReadLines(invalid, [&](const std::string& text) {
        config_file::ParseList(text, rgba);
    }), "invalid lists accepted");
    Require(rgba[0] == 0.0f && rgba[1] == 0.25f && rgba[2] == 0.5f && rgba[3] == 1.0f,
            "invalid list partially replaced previous values");
    struct {
        bool flags[19]{};
        bool guard = true;
    } storage;
    const std::string flags = "1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0,1";
    config_file::ParseList(flags, storage.flags);
    Require(storage.flags[18] && storage.guard, "list did not respect array bounds");
    std::istringstream extra(flags + ",0");
    Require(!config_file::ReadLines(extra, [&](const std::string& text) {
        config_file::ParseList(text, storage.flags);
    }) && storage.guard, "extra item wrote beyond end of array");
}

std::string Contents(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

void TestRelativeSave(const std::filesystem::path& directory) {
    const auto original = std::filesystem::current_path();
    const auto other = directory / L"other";
    std::filesystem::create_directory(other);
    std::filesystem::current_path(directory);
    bool committed;
    {
        config_file::PendingFile pending(L"relative.ini");
        config_file::PendingFile abandoned(L"unused.ini");
        pending.Stream() << "first directory";
        std::filesystem::current_path(other);
        committed = pending.Commit();
    }
    std::filesystem::current_path(original);
    const auto target = directory / L"relative.ini";
    Require(committed && Contents(target) == "first directory", "working directory change lost save");
    Require(std::filesystem::is_empty(other), "save followed working directory change");
    std::filesystem::remove(target);
    std::filesystem::remove(other);
    Require(std::filesystem::is_empty(directory), "working directory change leaked temporary file");
}

void TestSave(const std::filesystem::path& directory) {
    Require(std::filesystem::is_directory(directory) && std::filesystem::is_empty(directory),
            "expected an empty directory for save tests");
    const auto target = directory / L"测试.ini";
    const std::string legacy = "\xD6\xD0\xCE\xC4=1";
    const auto expected = legacy + "\r\n\r\nLogLevel=WARN\r\n";
    {
        config_file::PendingFile file(target);
        file.Stream() << legacy << '\n';
        app_log::SetLevel(app_log::Level::Warn);
        app_log::WriteConfigLevel(file.Stream());
        Require(!std::filesystem::exists(target), "unfinished file visible to readers");
        Require(file.Commit(), "new file commit failed");
    }
    Require(Contents(target) == expected, "legacy encoding or log level changed");
    {
        const auto invalid = target.native() + L'\0' + L".tmp";
        config_file::PendingFile blocked(invalid);
        Require(!blocked.Stream().is_open() && !blocked.Commit(), "embedded NUL truncated file path");
    }
    {
        config_file::PendingFile file(target);
        file.Stream() << "incomplete";
        file.Stream().setstate(std::ios::badbit);
        Require(!file.Commit(), "failed stream replaced previous file");
    }
    {
        config_file::PendingFile abandoned(target);
        abandoned.Stream() << "abandoned";
    }
    Require(Contents(target) == expected, "previous contents lost on failure");
    {
        std::ifstream reader(target, std::ios::binary);
        Require(reader.is_open(), "cannot hold target open");
        config_file::PendingFile blocked(target);
        blocked.Stream() << "locked";
        Require(!blocked.Commit(), "file still held by a reader was replaced");
    }
    Require(Contents(target) == expected, "failed replacement lost previous contents");
    {
        config_file::PendingFile first(target);
        config_file::PendingFile second(target);
        first.Stream() << "one";
        second.Stream() << "two";
        Require(first.Commit() && Contents(target) == "one", "first replacement failed");
        Require(second.Commit() && Contents(target) == "two", "overlapping save corrupted output");
    }
    {
        config_file::PendingFile blocked(directory / L"blocked");
        std::filesystem::create_directory(directory / L"blocked");
        Require(!blocked.Commit(), "directory replaced by config");
        std::filesystem::remove(directory / L"blocked");
    }
    {
        config_file::PendingFile missing(directory / L"missing" / L"file.ini");
        Require(!missing.Stream().is_open() && !missing.Commit(), "missing directory accepted");
    }
    std::filesystem::remove(target);
    Require(std::filesystem::is_empty(directory), "temporary files leaked");
}

} // namespace

int main(int argc, char** argv) {
    try {
        Require(argc == 2, "expected an empty test directory");
        const auto directory = std::filesystem::absolute(argv[1]);
        TestParsing();
        TestSave(directory);
        TestRelativeSave(directory);
        std::cout << "PASS: config parsing, array bounds, legacy bytes, save failure and replacement\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
