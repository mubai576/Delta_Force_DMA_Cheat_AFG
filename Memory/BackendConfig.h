#pragma once

#include <string>

// Minimal parser for the optional Backend.ini file.
//
// Format:
//   # comment
//   Backend=sjz|local|dma|atkf1
//   Atkf1Device=atkf1
//   Atkf1Device=atkf1://quic=192.168.1.100:8443
//
// Section headers such as [Backend] are ignored; keys are case-insensitive.
// Unknown keys and lines without '=' are ignored for forward compatibility.
namespace backend_config {

struct Values {
    bool hasBackend = false;
    std::string backend;  // normalized to lowercase
    bool hasAtkf1Device = false;
    std::string atkf1Device;
};

// Parses text into values. Returns false and writes error on invalid values.
bool ParseText(const std::string& text, Values& values, std::string* error);

// Loads a Backend.ini file. A missing file succeeds with found=false.
bool LoadFile(const std::string& path, Values& values, bool& found,
              std::string* error);

}  // namespace backend_config
