#include "../Function/Logger.h"
#include "../Function/LoggerConfig.h"

#include <fcntl.h>
#include <io.h>
#include <filesystem>
#include <iostream>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

app_log::Level LoggerPeerLevel();
void LoggerPeerWrite(int value);
void LoggerPeerConcurrentWrite(int worker, int record);

namespace {

std::filesystem::path captureDirectory;

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

class Capture {
public:
    explicit Capture(FILE* stream) : stream_(stream) {
        static unsigned int nextFile = 0;
        path_ = captureDirectory / ("capture-" + std::to_string(++nextFile) + ".tmp");
        Require(_wfopen_s(&file_, path_.c_str(), L"w+b") == 0 && file_, "capture file open failed");
        std::fflush(stream_);
        saved_ = _dup(_fileno(stream_));
        if (saved_ < 0 || _dup2(_fileno(file_), _fileno(stream_)) != 0) {
            if (saved_ >= 0) _close(saved_);
            std::fclose(file_);
            throw std::runtime_error("capture redirection failed");
        }
        mode_ = _setmode(_fileno(stream_), _O_BINARY);
    }

    ~Capture() {
        std::fflush(stream_);
        _dup2(saved_, _fileno(stream_));
        if (mode_ >= 0) _setmode(_fileno(stream_), mode_);
        _close(saved_);
        std::fclose(file_);
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }

    std::string Text() {
        std::fflush(stream_);
        std::rewind(file_);
        std::string result;
        char buffer[4096];
        std::size_t size;
        while ((size = std::fread(buffer, 1, sizeof(buffer), file_)) != 0) {
            result.append(buffer, size);
        }
        return result;
    }

    Capture(const Capture&) = delete;
    Capture& operator=(const Capture&) = delete;

private:
    FILE* stream_;
    std::filesystem::path path_;
    FILE* file_ = nullptr;
    int saved_ = -1;
    int mode_ = -1;
};

void TestLevels() {
    using app_log::Level;
    Require(app_log::GetLevel() == Level::Info, "default level must be INFO");
    const Level levels[] = {
        Level::Trace, Level::Debug, Level::Info, Level::Warn,
        Level::Error, Level::Fatal, Level::Off
    };
    for (const auto minimum : levels) {
        app_log::SetLevel(minimum);
        Require(LoggerPeerLevel() == minimum, "level not shared across translation units");
        for (const auto candidate : levels) {
            Require(app_log::IsEnabled(candidate) ==
                (candidate != Level::Off && candidate >= minimum), "incorrect level threshold");
        }
    }
    app_log::SetLevel(Level::Info);
}

void TestParsing() {
    using app_log::Level;
    struct Case { const char* text; Level level; };
    const Case cases[] = {
        { "trace", Level::Trace }, { "DeBuG", Level::Debug }, { "INFO", Level::Info },
        { "warn", Level::Warn }, { "WARNING", Level::Warn }, { "error", Level::Error },
        { "fatal", Level::Fatal }, { "off", Level::Off }
    };
    for (const auto& test : cases) {
        auto level = Level::Info;
        Require(app_log::ParseLevel(test.text, level) && level == test.level, "level parsing failed");
    }
    for (const auto* text : { "", "verbose", "debugging", " info", "info ", "2" }) {
        auto level = Level::Warn;
        Require(!app_log::ParseLevel(text, level) && level == Level::Warn,
            "invalid level must be rejected without changing output");
    }
}

void TestFilteringAndRouting() {
    app_log::SetLevel(app_log::Level::Info);
    Capture output(stdout);
    Capture errors(stderr);
    int evaluated = 0;
    LOG_TRACE("Test", "trace %d", ++evaluated);
    LOG_DEBUG("Test", "debug %d", ++evaluated);
    LOG_INFO("Test", "info %d", ++evaluated);
    int levelCalls = 0;
    auto currentLevel = [&] { ++levelCalls; return app_log::Level::Info; };
    APP_LOG_AT(currentLevel(), "Test", "dynamic level");
    Require(levelCalls == 1, "dynamic level expression evaluated more than once");
    LoggerPeerWrite(42);
    LOG_WARN("Test", "warning");
    LOG_ERROR("Test", "error");
    LOG_FATAL("Test", "fatal");
    Require(evaluated == 1, "filtered arguments must not be evaluated");
    app_log::SetLevel(app_log::Level::Off);
    LOG_FATAL("Runtime", "hidden while OFF");
    app_log::SetLevel(app_log::Level::Debug);
    LOG_DEBUG("Runtime", "enabled immediately");
    app_log::SetLevel(app_log::Level::Warn);
    LOG_INFO("Runtime", "hidden after switch");
    LOG_WARN("Runtime", "warning immediately");
    app_log::SetLevel(app_log::Level::Info);
    const auto out = output.Text();
    const auto err = errors.Text();
    Require(out.find("[INFO] [Test] info 1\n") != std::string::npos, "missing INFO output");
    Require(out.find("[INFO] [Peer] value=42\n") != std::string::npos, "peer did not use shared logger");
    Require(out.find("trace") == std::string::npos && out.find("debug") == std::string::npos,
        "filtered messages leaked");
    Require(out.find("[WARN]") == std::string::npos, "warning went to stdout");
    Require(err.find("[WARN] [Test] warning\n") != std::string::npos, "warning not on stderr");
    Require(err.find("[ERROR] [Test] error\n") != std::string::npos, "error not on stderr");
    Require(err.find("[FATAL] [Test] fatal\n") != std::string::npos, "fatal not on stderr");
    Require(out.find("[DEBUG] [Runtime] enabled immediately\n") != std::string::npos &&
        err.find("[WARN] [Runtime] warning immediately\n") != std::string::npos,
        "runtime level changes did not apply immediately");
    Require(out.find("hidden") == std::string::npos && err.find("hidden") == std::string::npos,
        "runtime filtering did not suppress disabled messages");
}

void TestFormatting() {
    app_log::SetLevel(app_log::Level::Trace);
    Capture output(stdout);
    const std::string payload(8192, 'x');
    LOG_INFO("Format", "payload=%s", payload.c_str());
    LOG_INFO("Format", "first\nsecond\rthird\r\n");
    LOG_INFO("Format", "%s", "100% literal");
    LOG_INFO(nullptr, "fallback module");
    LOG_INFO("Line\r\nBreak", "\r\n");
    LOG_INFO("编码", "中文日志 UTF-8");
    app_log::Write(app_log::Level::Info, "Binary", std::string("a\0b\nend", 7));
    app_log::Write(app_log::Level::Info, "\nMix\r", payload + "\r\n\n\rX\rY\nZ\r\n");
    app_log::Message parts;
    parts.Append("count=%d", 3);
    parts.Append(" name=%s", "sample");
    app_log::Write(app_log::Level::Trace, "Parts", parts.Text());
    const auto text = output.Text();
    Require(text.find("payload=" + payload + "\n") != std::string::npos, "long log was truncated");
    Require(text.find("first\\nsecond\\rthird\n") != std::string::npos, "line breaks not normalized");
    Require(text.find("100% literal\n") != std::string::npos, "literal percent corrupted");
    Require(text.find("[应用] fallback module\n") != std::string::npos, "null module fallback missing");
    Require(text.find("[编码] 中文日志 UTF-8\n") != std::string::npos, "UTF-8 log text was corrupted");
    Require(text.find("[Line\\r\\nBreak] \n") != std::string::npos, "module can split a record");
    Require(text.find(std::string("a\0b\\nend\n", 9)) != std::string::npos, "binary data truncated");
    Require(text.find("[\\nMix\\r] " + payload + "\\r\\n\\n\\rX\\rY\\nZ\n") != std::string::npos,
        "consecutive or separated line breaks changed");
    Require(text.find("[TRACE] [Parts] count=3 name=sample\n") != std::string::npos, "message assembly failed");
    std::istringstream lines(text);
    std::string line;
    const std::regex prefix(R"(^\[\d{2}:\d{2}:\d{2}\.\d{3}\] \[(INFO|TRACE)\] \[[^\]]+\] .*$)");
    int count = 0;
    while (std::getline(lines, line)) {
        Require(std::regex_match(line, prefix), "invalid timestamp/level/module prefix");
        ++count;
    }
    Require(count == 9, "each record must occupy exactly one line");
}

void TestColors() {
    app_log::SetLevel(app_log::Level::Info);
    app_log::SetColorMode(app_log::ColorMode::Always);
    Capture output(stdout);
    LOG_INFO("颜色", "彩色级别");
    app_log::SetColorMode(app_log::ColorMode::Never);
    LOG_INFO("颜色", "无色级别");
    app_log::SetColorMode(app_log::ColorMode::Auto);
    const auto text = output.Text();
    Require(text.find("\x1B[32m[INFO]\x1B[0m [颜色] 彩色级别\n") != std::string::npos,
        "colored level label missing");
    Require(text.find("\x1B[32m[INFO]\x1B[0m [颜色] 无色级别\n") == std::string::npos,
        "disabled color mode still emitted escape codes");
    Require(text.find("[INFO] [颜色] 无色级别\n") != std::string::npos,
        "plain log missing after disabling color");
}

void TestOff() {
    app_log::SetLevel(app_log::Level::Off);
    Capture output(stdout);
    Capture errors(stderr);
    int evaluated = 0;
    LOG_INFO("Off", "%d", ++evaluated);
    LOG_FATAL("Off", "%d", ++evaluated);
    app_log::Write(app_log::Level::Off, "Off", "not a message severity");
    Require(output.Text().empty() && errors.Text().empty() && evaluated == 0, "OFF did not silence logs");
}

void TestConcurrency() {
    app_log::SetLevel(app_log::Level::Info);
    Capture output(stdout);
    constexpr int workers = 8;
    constexpr int records = 100;
    std::vector<std::thread> threads;
    for (int worker = 0; worker < workers; ++worker) {
        threads.emplace_back([worker, records] {
            for (int record = 0; record < records; ++record) {
                if (worker % 2 == 0) LoggerPeerConcurrentWrite(worker, record);
                else LOG_INFO("Concurrent", "worker=%d record=%d END", worker, record);
            }
        });
    }
    for (auto& thread : threads) thread.join();
    const std::regex format(R"(^\[\d{2}:\d{2}:\d{2}\.\d{3}\] \[INFO\] \[Concurrent\] worker=(\d+) record=(\d+) END$)");
    std::istringstream lines(output.Text());
    std::set<std::pair<int, int>> seen;
    std::string line;
    while (std::getline(lines, line)) {
        std::smatch match;
        Require(std::regex_match(line, match, format), "concurrent records interleaved");
        const int worker = std::stoi(match[1].str());
        const int record = std::stoi(match[2].str());
        Require(worker >= 0 && worker < workers && record >= 0 && record < records,
            "invalid concurrent record");
        Require(seen.emplace(worker, record).second, "duplicate concurrent record");
    }
    Require(seen.size() == workers * records, "concurrent records lost");
}

void TestConfigParsing() {
    using app_log::Level;
    struct Case { const char* text; Level expected; bool found; };
    const Case cases[] = {
        { "", Level::Info, false },
        { "OtherSetting=1\r\n", Level::Info, false },
        { "LogLevel=invalid\n", Level::Info, false },
        { "LogLevel=2\n", Level::Info, false },
        { "# LogLevel=TRACE\n; LogLevel=OFF\n", Level::Info, false },
        { "LogLevel=\n", Level::Info, false },
        { "LogLevel=TRACE", Level::Trace, true },
        { " \tLogLevel = DeBuG \t\r\n", Level::Debug, true },
        { "\xEF\xBB\xBFLogLevel=WARN\r\n", Level::Warn, true },
        { "LogLevel=warning\n", Level::Warn, true },
        { "\xD6\xD0\xCE\xC4=1\r\nLogLevel=ERROR\r\n", Level::Error, true },
        { "LogLevel=TRACE\nLogLevel=OFF\nLogLevel=invalid\n", Level::Off, true },
    };
    for (const auto& test : cases) {
        auto level = Level::Info;
        std::istringstream input(test.text);
        Require(app_log::ReadConfigLevel(input, level) == test.found && level == test.expected,
            "config parsing/fallback failed");
    }
    auto level = Level::Warn;
    std::istringstream broken("LogLevel=TRACE\n");
    broken.setstate(std::ios::badbit);
    Require(!app_log::ReadConfigLevel(broken, level) && level == Level::Warn,
        "failed config stream changed level");
}

void TestConfigPersistence() {
    using app_log::Level;
    const auto path = captureDirectory / "LoggerConfig-roundtrip.ini";
    const auto filename = path.string();
    const std::string legacy = "\xD6\xD0\xCE\xC4=1\r\nOtherSetting=42";
    const auto writeConfig = [&](const std::string& contents) {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << contents;
        output.close();
        Require(!output.fail(), "test config write failed");
    };
    const Level levels[] = {
        Level::Trace, Level::Debug, Level::Info, Level::Warn,
        Level::Error, Level::Fatal, Level::Off
    };
    for (const auto level : levels) {
        // Exercise the standalone append API with an existing legacy file.
        writeConfig(legacy);
        app_log::SetLevel(level);
        Require(app_log::AppendConfigLevel(filename), "log level save failed");
        std::ifstream input(path, std::ios::binary);
        std::ostringstream contents;
        contents << input.rdbuf();
        const std::string expected = legacy + "\r\nLogLevel=" + app_log::LevelName(level) + "\r\n";
        Require(contents.str() == expected, "config bytes changed or duplicate LogLevel key");
        input.close();
        app_log::SetLevel(level == Level::Info ? Level::Warn : Level::Info);
        Require(app_log::LoadConfigLevel(filename) && app_log::GetLevel() == level,
            "saved level did not restore");
    }

    // Runtime selection can change a loaded value; explicit reload restores it.
    app_log::SetLevel(Level::Debug);
    Require(app_log::GetLevel() == Level::Debug && LoggerPeerLevel() == Level::Debug,
        "runtime level change not shared");
    Require(app_log::LoadConfigLevel(filename) && app_log::GetLevel() == Level::Off,
        "explicit reload did not restore saved level");

    writeConfig(legacy);
    app_log::SetLevel(Level::Info);
    Require(!app_log::LoadConfigLevel(filename) && app_log::GetLevel() == Level::Info,
        "legacy config must preserve INFO default");
    writeConfig("LogLevel=invalid\r\n");
    app_log::SetLevel(Level::Warn);
    Require(!app_log::LoadConfigLevel(filename) && app_log::GetLevel() == Level::Warn,
        "invalid config must preserve active level");
    std::error_code error;
    Require(std::filesystem::remove(path, error) && !error, "test config cleanup failed");
    Require(!app_log::LoadConfigLevel(filename) && app_log::GetLevel() == Level::Warn,
        "missing config must preserve active level");
    Require(!app_log::AppendConfigLevel(captureDirectory.string()),
        "write failure must be reported");
    app_log::SetLevel(Level::Info);
}

} // namespace

int main(int argc, char** argv) {
    try {
        Require(argc == 2, "expected capture directory argument");
        captureDirectory = argv[1];
        TestLevels();
        TestParsing();
        TestFilteringAndRouting();
        TestFormatting();
        TestColors();
        TestOff();
        TestConcurrency();
        TestConfigParsing();
        TestConfigPersistence();
        app_log::SetLevel(app_log::Level::Info);
        std::cout << "PASS: Logger 9 groups (levels, parsing, filtering/routing, formatting, color, off, concurrency, config parsing, persistence); 800 concurrent records\n";
        return 0;
    }
    catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
