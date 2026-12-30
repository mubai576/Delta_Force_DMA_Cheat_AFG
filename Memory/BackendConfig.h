#pragma once

#include <string>

// Minimal parser/writer for the optional Backend.ini file.
//
// Supported ATK configuration:
//   # comment
//   Backend=atk
//   AtkMode=local|quic|l2|vmcall
//   AtkLocal=atk
//   AtkQuic=atk://quic=192.168.1.100:8443
//   AtkL2=atk://l2=auto,backend=npcap
//   AtkVmcall=atk://transport=vmcall
//   AtkDevice=atk://quic=192.168.1.100:8443   (legacy/current selected spec)
//
// Legacy keys are still accepted for compatibility: Backend=atkf1 and
// Atkf1Device=.... Unsupported legacy backends (sjz/local/dma) are rejected
// by the caller after parsing.
// Section headers such as [Backend] are ignored; keys are case-insensitive.
// Unknown keys and lines without '=' are ignored for forward compatibility.
// Backend.ini 的解析、校验和写回规则：兼容旧 ATK 键名，但不接受已移除后端。
namespace backend_config {

struct Values {
    bool hasBackend = false;
    std::string backend;  // normalized to lowercase
    bool hasMode = false;
    std::string mode;     // normalized to local|quic|l2|vmcall
    bool hasLocalDevice = false;
    std::string localDevice;
    bool hasQuicDevice = false;
    std::string quicDevice;
    bool hasL2Device = false;
    std::string l2Device;
    bool hasVmcallDevice = false;
    std::string vmcallDevice;
    bool hasAtkDevice = false;
    std::string atkDevice;  // legacy AtkDevice/Atkf1Device key
};

bool IsValidMode(const std::string& mode);

// Parses text into values. Returns false and writes error on invalid values.
bool ParseText(const std::string& text, Values& values, std::string* error);

// Loads a Backend.ini file. A missing file succeeds with found=false.
bool LoadFile(const std::string& path, Values& values, bool& found,
              std::string* error);

// Writes values to path (truncating the file). Values containing CR/LF are
// rejected so the INI structure stays intact.
bool SaveFile(const std::string& path, const Values& values, std::string* error);

}  // namespace backend_config
