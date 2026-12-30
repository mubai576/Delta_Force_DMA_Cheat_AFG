#include "../Memory/AtkBackend.h"

#include <cstring>
#include <iostream>
#include <string>
#include <vector>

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
    using namespace atk_backend;

    CHECK(std::string(DeviceSpec()) == "atk");
    CHECK(!IsAtkDeviceSpec(nullptr));
    CHECK(!IsAtkDeviceSpec(""));
    CHECK(IsAtkDeviceSpec("atk"));
    CHECK(IsAtkDeviceSpec("ATK"));
    CHECK(IsAtkDeviceSpec("atk://quic=127.0.0.1:8443"));
    CHECK(IsAtkDeviceSpec(
        "atk://quic=192.168.1.100:8443,target=fpga,id=test,timeout=5000"));
    CHECK(IsAtkDeviceSpec("atk:quic=127.0.0.1:8443"));
    CHECK(IsAtkDeviceSpec("atk://l2=auto,backend=npcap"));
    CHECK(IsAtkDeviceSpec("atk://l2=02:00:00:00:00:01,if=0,backend=npcap"));
    CHECK(IsAtkDeviceSpec("atk://l2=auto"));
    CHECK(IsAtkDeviceSpec("atk://transport=vmcall"));
    CHECK(IsAtkDeviceSpec("atk://transport=vmexit"));
    CHECK(IsAtkDeviceSpec("atk://vmcall=1"));
    CHECK(!IsAtkDeviceSpec("atkf1"));
    CHECK(!IsAtkDeviceSpec("atkf1://quic=127.0.0.1:8443"));
    CHECK(!IsAtkDeviceSpec("atk10"));
    CHECK(!IsAtkDeviceSpec("atkx"));
    CHECK(!IsAtkDeviceSpec("fpga"));
    CHECK(!IsAtkDeviceSpec("atk\n"));
    CHECK(!IsAtkDeviceSpec(" atk"));

    Mode mode = Mode::L2;
    CHECK(ClassifyDeviceSpec("atk", &mode) && mode == Mode::Local);
    CHECK(ClassifyDeviceSpec("atk://quic=127.0.0.1:8443", &mode) &&
          mode == Mode::Quic);
    CHECK(ClassifyDeviceSpec("atk://host=127.0.0.1,port=8443", &mode) &&
          mode == Mode::Quic);
    CHECK(ClassifyDeviceSpec("atk://l2=auto,backend=npcap", &mode) &&
          mode == Mode::L2);
    CHECK(ClassifyDeviceSpec("atk://transport=vmcall", &mode) &&
          mode == Mode::Vmcall);
    CHECK(ClassifyDeviceSpec("atk://transport=vmexit", &mode) &&
          mode == Mode::Vmcall);
    CHECK(ClassifyDeviceSpec("atk://vmcall=true", &mode) &&
          mode == Mode::Vmcall);
    CHECK(ClassifyDeviceSpec("atk://transport=ioctl", &mode) &&
          mode == Mode::Local);
    CHECK(!ClassifyDeviceSpec("fpga", &mode));
    CHECK(!ClassifyDeviceSpec("atkf1", &mode));
    CHECK(ModeMatchesDeviceSpec(Mode::Local, "atk"));
    CHECK(!ModeMatchesDeviceSpec(Mode::Quic, "atk"));
    CHECK(ModeMatchesDeviceSpec(Mode::Quic, "atk://quic=127.0.0.1:8443"));
    CHECK(ModeMatchesDeviceSpec(Mode::L2, "atk://l2=auto,backend=npcap"));
    CHECK(ModeMatchesDeviceSpec(Mode::Vmcall,
                                "atk://transport=vmcall"));
    CHECK(!ModeMatchesDeviceSpec(Mode::Vmcall, "atk"));
    CHECK(std::strcmp(ModeKey(Mode::Local), "local") == 0);
    CHECK(std::strcmp(ModeKey(Mode::Quic), "quic") == 0);
    CHECK(std::strcmp(ModeKey(Mode::L2), "l2") == 0);
    CHECK(std::strcmp(ModeKey(Mode::Vmcall), "vmcall") == 0);
    CHECK(std::strcmp(ModeLabel(Mode::Local), "ATK Local") == 0);
    CHECK(std::strcmp(ModeLabel(Mode::Quic), "ATK QUIC") == 0);
    CHECK(std::strcmp(ModeLabel(Mode::L2), "ATK L2") == 0);
    CHECK(std::strcmp(ModeLabel(Mode::Vmcall), "ATK VMCALL") == 0);
    CHECK(std::strcmp(ActiveModeLabel(), "ATK Local") == 0);

    const std::string tooLong = "atk://quic=" + std::string(260, 'a');
    CHECK(!IsAtkDeviceSpec(tooLong.c_str()));

    std::string error;
    CHECK(SetDeviceSpec("atk", &error));
    CHECK(error.empty());
    CHECK(DeviceSpec() == "atk");
    CHECK(std::strcmp(ActiveModeLabel(), "ATK Local") == 0);
    auto args = BuildVmmArgs();
    CHECK(args.size() == 3);
    CHECK(args.size() == 3 && args[0] == "-norefresh");
    CHECK(args.size() == 3 && args[1] == "-device");
    CHECK(args.size() == 3 && args[2] == "atk");

    const std::string quic =
        "atk://quic=192.168.1.100:8443,id=test,name=Client,target=atk";
    CHECK(SetDeviceSpec(quic.c_str(), &error));
    CHECK(error.empty());
    CHECK(DeviceSpec() == quic);
    CHECK(std::strcmp(ActiveModeLabel(), "ATK QUIC") == 0);
    args = BuildVmmArgs();
    CHECK(args.size() == 3 && args[2] == quic);

    const std::string l2 =
        "atk://l2=auto,if=0,backend=npcap,timeout=250";
    CHECK(SetDeviceSpec(l2.c_str(), &error));
    CHECK(error.empty());
    CHECK(DeviceSpec() == l2);
    CHECK(std::strcmp(ActiveModeLabel(), "ATK L2") == 0);
    args = BuildVmmArgs();
    CHECK(args.size() == 3 && args[2] == l2);

    const std::string vmcall = "atk://transport=vmcall";
    CHECK(SetDeviceSpec(vmcall.c_str(), &error));
    CHECK(error.empty());
    CHECK(DeviceSpec() == vmcall);
    CHECK(std::strcmp(ActiveModeLabel(), "ATK VMCALL") == 0);
    args = BuildVmmArgs();
    CHECK(args.size() == 3 && args[2] == vmcall);

    CHECK(!SetDeviceSpec(tooLong.c_str(), &error));
    CHECK(!error.empty());
    CHECK(DeviceSpec() == vmcall);  // failed update keeps previous spec

    CHECK(!SetDeviceSpec("atkf1", &error));
    CHECK(DeviceSpec() == vmcall);

    CHECK(!SetDeviceSpec("fpga", &error));
    CHECK(DeviceSpec() == vmcall);

    CHECK(SetDeviceSpec("atk", &error));
    CHECK(DeviceSpec() == "atk");

    if (g_failures != 0) {
        std::cerr << "AtkBackendTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "AtkBackendTests: all checks passed\n";
    return 0;
}
