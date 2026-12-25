#pragma once
#include <opxy/audio_transport.hpp>
#include <opxy/ui/PageHeader.hpp>

namespace vibe {
using Frame = opxy::draw::AffineFrame<0, 0, 227, 16, 16>;
struct DisplayState { opxy::draw::PageHeader header; };
}
