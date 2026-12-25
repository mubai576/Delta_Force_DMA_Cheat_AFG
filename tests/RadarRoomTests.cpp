#include "../Radar/RoomId.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void Require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

}  // namespace

int main() {
    Require(Radar::IsValidRoomId("room-01_A"), "valid room id accepted");
    Require(Radar::IsValidRoomId(""), "empty room id selects the default");
    Require(!Radar::IsValidRoomId("room 01"), "spaces rejected");
    Require(!Radar::IsValidRoomId("room/01"), "path separators rejected");
    Require(!Radar::IsValidRoomId(std::string(33, 'a')), "overlong id rejected");
    Require(Radar::NormalizeRoomId("") == "default", "empty id defaults");
    Require(Radar::NormalizeRoomId("team-42") == "team-42", "valid id preserved");
    Require(Radar::NormalizeRoomId("bad id") == "default", "invalid id defaults");
    Require(Radar::IsValidAccessToken("radar-token_01"), "valid access token accepted");
    Require(!Radar::IsValidAccessToken("bad token"), "spaces rejected in access token");
    Require(Radar::NormalizeAccessToken("bad token").empty(), "invalid token removed");
    Require(Radar::UrlEncode("alpha beta&x") == "alpha%20beta%26x",
            "query values are URL encoded");
    Require(Radar::BuildWebUrl("radar.example:9000", "radar.example", "9000",
                               "team-42") ==
                "http://radar.example:9000/?version=10&ip=radar.example&port=9000&room=team-42",
            "share URL carries the room id");
    Require(Radar::BuildWebUrl("host:9000", "host name", "9&00", "") ==
                "http://host:9000/?version=10&ip=host%20name&port=9%2600&room=default",
            "share URL encodes values and supplies the default room");
    Require(Radar::BuildWebUrl("0.0.0.0:9000", "0.0.0.0", "9000", "team-42") ==
                "http://127.0.0.1:9000/?version=10&ip=127.0.0.1&port=9000&room=team-42",
            "wildcard listen address becomes a browser-accessible address");
    Require(Radar::BuildWebUrl("radar.example:9000", "radar.example", "9000",
                               "team-42", "radar-token_01") ==
                "http://radar.example:9000/?version=10&ip=radar.example&port=9000&room=team-42#token=radar-token_01",
            "share URL carries the token in the fragment");

    std::cout << "Radar room tests passed.\n";
    return 0;
}
