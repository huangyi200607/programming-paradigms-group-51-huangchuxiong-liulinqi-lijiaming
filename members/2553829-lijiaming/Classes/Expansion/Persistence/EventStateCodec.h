#pragma once

#include <string>
#include <string_view>

#include "Expansion/Events/RunEvents.h"

namespace deckbuilder::expansion::events {
std::string encodeEventState(const EventState& state);
std::optional<EventState> decodeEventState(std::string_view payload);
std::string encodeRunEvents(const RunEventState& state);
std::optional<RunEventState> decodeRunEvents(std::string_view line);
}  // namespace deckbuilder::expansion::events
