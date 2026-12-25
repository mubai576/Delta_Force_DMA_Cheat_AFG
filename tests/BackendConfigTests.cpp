#include "../Memory/BackendConfig.h"
#include "../Memory/Atkf1Backend.h"

#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void Check(bool condition, int line, const char* expression) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << "\n";
        ++g_failures;
    }
}

#define CHECK(expression) Check((expression), __LINE__, #expression)

}  // namespace

int main() {
    using namespace backend_config;

    Values values;
    std::string error;

    // Full example with BOM, comments, sections, CRLF, case-insensitive keys.
    const std::string text =
        "\xEF\xBB\xBF# comment\r\n"
        "[Backend]\r\n"
        "  Backend = ATKF1 \r\n"
        "; another comment\r\n"
        "Atkf1Device=atkf1://quic=192.168.1.100:8443,id=afg-client\r\n"
        "UnknownKey=ignored\r\n";
    CHECK(ParseText(text, values, &error));
    CHECK(error.empty());
    CHECK(values.hasBackend && values.backend == "atkf1");
    CHECK(values.hasAtkf1Device &&
          values.atkf1Device == "atkf1://quic=192.168.1.100:8443,id=afg-client");
    CHECK(atkf1_backend::IsAtkf1DeviceSpec(values.atkf1Device.c_str()));

    // Empty/default template only sets Atkf1Device and leaves backend unset.
    Values templateValues;
    CHECK(ParseText("Atkf1Device=atkf1\n# Backend=atkf1\n",
                    templateValues, &error));
    CHECK(!templateValues.hasBackend);
    CHECK(templateValues.hasAtkf1Device && templateValues.atkf1Device == "atkf1");

    // Empty recognized values are errors.
    CHECK(!ParseText("Backend=\n", values, &error));
    CHECK(!error.empty());
    CHECK(!ParseText("Atkf1Device =   \n", values, &error));

    // Malformed lines and unknown keys are ignored; last recognized value wins.
    CHECK(ParseText("not a key value\nBackend=dma\nBackend=Local\n",
                    values, &error));
    CHECK(values.hasBackend && values.backend == "local");

    // Missing file succeeds with found=false.
    bool found = true;
    CHECK(LoadFile("Z:\\definitely-missing\\Backend.ini", values, found, &error));
    CHECK(!found);
    CHECK(!values.hasBackend && !values.hasAtkf1Device);

    if (g_failures != 0) {
        std::cerr << "BackendConfigTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "BackendConfigTests: all checks passed\n";
    return 0;
}
