#include "../Function/Logger.h"

app_log::Level LoggerPeerLevel() {
    return app_log::GetLevel();
}

void LoggerPeerWrite(int value) {
    LOG_INFO("Peer", "value=%d", value);
}

void LoggerPeerConcurrentWrite(int worker, int record) {
    LOG_INFO("Concurrent", "worker=%d record=%d END", worker, record);
}
