#pragma once

#include "ObservationView.h"

namespace afg::data {

class ObservationReader {
public:
    virtual ~ObservationReader() = default;
    virtual ObservationView view() const = 0;
};

class CameraPublisher {
public:
    virtual ~CameraPublisher() = default;
    virtual bool publish_camera(
        const core::WorldEpoch& epoch,
        StreamUpdate<CameraState> update) = 0;
};

class ObservationPublisher : public CameraPublisher {
public:
    virtual bool begin_epoch(core::WorldEpoch epoch) = 0;
    virtual bool publish_world(
        const core::WorldEpoch& epoch,
        StreamUpdate<WorldState> update) = 0;
    virtual bool publish_characters(
        const core::WorldEpoch& epoch,
        StreamUpdate<CharacterSet> update) = 0;
    virtual bool publish_local_player(
        const core::WorldEpoch& epoch,
        StreamUpdate<LocalPlayerState> update) = 0;
};

}  // namespace afg::data
