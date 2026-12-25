#include "../Memory/Atkf1Backend.h"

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
    using namespace atkf1_backend;

    CHECK(!IsAtkf1DeviceSpec(nullptr));
    CHECK(!IsAtkf1DeviceSpec(""));
    CHECK(IsAtkf1DeviceSpec("atkf1"));
    CHECK(IsAtkf1DeviceSpec("ATKF1"));
    CHECK(IsAtkf1DeviceSpec("atkf1://quic=127.0.0.1:8443"));
    CHECK(IsAtkf1DeviceSpec(
        "atkf1://quic=192.168.1.100:8443,target=fpga,id=test,timeout=5000"));
    CHECK(IsAtkf1DeviceSpec("atkf1:quic=127.0.0.1:8443"));
    CHECK(!IsAtkf1DeviceSpec("atkf10"));
    CHECK(!IsAtkf1DeviceSpec("fpga"));
    CHECK(!IsAtkf1DeviceSpec("atkf1x"));
    CHECK(!IsAtkf1DeviceSpec("atkf1\n"));
    CHECK(!IsAtkf1DeviceSpec(" atkf1"));

    const std::string tooLong = "atkf1://quic=" + std::string(260, 'a');
    CHECK(!IsAtkf1DeviceSpec(tooLong.c_str()));

    std::string error;
    CHECK(SetDeviceSpec("atkf1", &error));
    CHECK(error.empty());
    CHECK(DeviceSpec() == "atkf1");
    auto args = BuildVmmArgs();
    CHECK(args.size() == 3);
    CHECK(args.size() == 3 && args[0] == "-norefresh");
    CHECK(args.size() == 3 && args[1] == "-device");
    CHECK(args.size() == 3 && args[2] == "atkf1");

    const std::string quic =
        "atkf1://quic=192.168.1.100:8443,id=test,name=Client,target=atkf1";
    CHECK(SetDeviceSpec(quic.c_str(), &error));
    CHECK(error.empty());
    CHECK(DeviceSpec() == quic);
    args = BuildVmmArgs();
    CHECK(args.size() == 3 && args[2] == quic);

    CHECK(!SetDeviceSpec(tooLong.c_str(), &error));
    CHECK(!error.empty());
    CHECK(DeviceSpec() == quic);  // failed update keeps previous spec

    CHECK(!SetDeviceSpec("fpga", &error));
    CHECK(DeviceSpec() == quic);

    CHECK(SetDeviceSpec("atkf1", &error));
    CHECK(DeviceSpec() == "atkf1");

    if (g_failures != 0) {
        std::cerr << "Atkf1BackendTests: " << g_failures << " failures\n";
        return 1;
    }
    std::cout << "Atkf1BackendTests: all checks passed\n";
    return 0;
}
