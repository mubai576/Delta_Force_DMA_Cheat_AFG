#include "../Memory/BackendConfig.h"
#include "../Memory/AtkBackend.h"

#include <cstdio>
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

    CHECK(IsValidMode("local"));
    CHECK(IsValidMode("quic"));
    CHECK(IsValidMode("l2"));
    CHECK(IsValidMode("vmcall"));
    CHECK(!IsValidMode("atk"));
    CHECK(!IsValidMode("local "));

    Values values;
    std::string error;

    // Full example with BOM, comments, sections, CRLF, case-insensitive keys.
    const std::string text =
        "\xEF\xBB\xBF# comment\r\n"
        "[ATK]\r\n"
        "  Backend = ATK \r\n"
        "; another comment\r\n"
        "AtkMode = QUIC\r\n"
        "AtkLocal=atk\r\n"
        "AtkQuic=atk://quic=192.168.1.100:8443,id=afg-client\r\n"
        "AtkL2=atk://l2=auto,backend=npcap\r\n"
        "AtkVmcall=atk://transport=vmcall\r\n"
        "AtkDevice=atk://quic=192.168.1.100:8443,id=afg-client\r\n"
        "UnknownKey=ignored\r\n";
    CHECK(ParseText(text, values, &error));
    CHECK(error.empty());
    CHECK(values.hasBackend && values.backend == "atk");
    CHECK(values.hasMode && values.mode == "quic");
    CHECK(values.hasLocalDevice && values.localDevice == "atk");
    CHECK(values.hasQuicDevice &&
          values.quicDevice == "atk://quic=192.168.1.100:8443,id=afg-client");
    CHECK(values.hasL2Device &&
          values.l2Device == "atk://l2=auto,backend=npcap");
    CHECK(values.hasVmcallDevice &&
          values.vmcallDevice == "atk://transport=vmcall");
    CHECK(values.hasAtkDevice &&
          values.atkDevice == "atk://quic=192.168.1.100:8443,id=afg-client");
    CHECK(atk_backend::IsAtkDeviceSpec(values.atkDevice.c_str()));

    // Legacy keys/values are still accepted for compatibility.
    Values legacy;
    CHECK(ParseText("Backend = ATKF1 \r\n"
                    "Atkf1Device=atk://l2=auto,backend=npcap\r\n",
                    legacy, &error));
    CHECK(legacy.hasBackend && legacy.backend == "atkf1");
    CHECK(!legacy.hasMode);
    CHECK(legacy.hasAtkDevice &&
          legacy.atkDevice == "atk://l2=auto,backend=npcap");
    CHECK(atk_backend::IsAtkDeviceSpec(legacy.atkDevice.c_str()));

    // Empty/default template only sets AtkLocal and leaves mode unset.
    Values templateValues;
    CHECK(ParseText("AtkLocal=atk\n# AtkMode=local\n# Backend=atk\n",
                    templateValues, &error));
    CHECK(!templateValues.hasMode);
    CHECK(!templateValues.hasBackend);
    CHECK(templateValues.hasLocalDevice && templateValues.localDevice == "atk");

    // Empty recognized values and invalid modes are errors.
    CHECK(!ParseText("Backend=\n", values, &error));
    CHECK(!error.empty());
    CHECK(!ParseText("AtkMode=\n", values, &error));
    CHECK(!error.empty());
    CHECK(!ParseText("AtkMode=atk\n", values, &error));
    CHECK(!error.empty());
    CHECK(!ParseText("AtkLocal=   \n", values, &error));
    CHECK(!ParseText("AtkQuic=\n", values, &error));
    CHECK(!ParseText("AtkL2=\n", values, &error));
    CHECK(!ParseText("AtkVmcall=\n", values, &error));
    CHECK(!ParseText("AtkDevice =   \n", values, &error));
    CHECK(!ParseText("Atkf1Device =   \n", values, &error));

    // Malformed lines and unknown keys are ignored; last recognized value wins.
    CHECK(ParseText("not a key value\nBackend=atk\nBackend=Atkf1\n"
                    "AtkMode=local\nAtkMode=L2\n",
                    values, &error));
    CHECK(values.hasBackend && values.backend == "atkf1");
    CHECK(values.hasMode && values.mode == "l2");
    CHECK(ParseText("AtkDevice=atk\nAtkf1Device=atk://l2=auto,backend=npcap\n",
                    values, &error));
    CHECK(values.hasAtkDevice &&
          values.atkDevice == "atk://l2=auto,backend=npcap");
    CHECK(ParseText("AtkMode=vmcall\n"
                    "AtkVmcall=atk://transport=vmcall\n",
                    values, &error));
    CHECK(values.hasMode && values.mode == "vmcall");
    CHECK(values.hasVmcallDevice &&
          values.vmcallDevice == "atk://transport=vmcall");

    // Missing file succeeds with found=false.
    bool found = true;
    CHECK(LoadFile("Z:\\definitely-missing\\Backend.ini", values, found, &error));
    CHECK(!found);
    CHECK(!values.hasBackend && !values.hasAtkDevice);

    // SaveFile round-trip and validation.
    Values saved;
    saved.hasBackend = true;
    saved.backend = "atk";
    saved.hasMode = true;
    saved.mode = "quic";
    saved.hasLocalDevice = true;
    saved.localDevice = "atk";
    saved.hasQuicDevice = true;
    saved.quicDevice = "atk://quic=192.168.1.100:8443";
    saved.hasL2Device = true;
    saved.l2Device = "atk://l2=auto,backend=npcap";
    saved.hasVmcallDevice = true;
    saved.vmcallDevice = "atk://transport=vmcall";
    saved.hasAtkDevice = true;
    saved.atkDevice = "atk://quic=192.168.1.100:8443";
    const std::string tempPath = "BackendConfigTests_tmp.ini";
    CHECK(SaveFile(tempPath, saved, &error));
    Values loaded;
    found = false;
    CHECK(LoadFile(tempPath, loaded, found, &error));
    CHECK(found);
    CHECK(loaded.hasBackend && loaded.backend == "atk");
    CHECK(loaded.hasMode && loaded.mode == "quic");
    CHECK(loaded.hasLocalDevice && loaded.localDevice == "atk");
    CHECK(loaded.hasQuicDevice &&
          loaded.quicDevice == "atk://quic=192.168.1.100:8443");
    CHECK(loaded.hasL2Device &&
          loaded.l2Device == "atk://l2=auto,backend=npcap");
    CHECK(loaded.hasVmcallDevice &&
          loaded.vmcallDevice == "atk://transport=vmcall");
    CHECK(loaded.hasAtkDevice &&
          loaded.atkDevice == "atk://quic=192.168.1.100:8443");
    std::remove(tempPath.c_str());

    Values invalid;
    invalid.hasLocalDevice = true;
    invalid.localDevice = "atk\nBackend=sjz";
    CHECK(!SaveFile(tempPath, invalid, &error));
    CHECK(!error.empty());
    std::remove(tempPath.c_str());

    if (g_failures != 0) {
        std::cerr << "BackendConfigTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "BackendConfigTests: all checks passed\n";
    return 0;
}
