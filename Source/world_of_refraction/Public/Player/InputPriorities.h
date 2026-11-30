// InputPriorities.h
// B-129: every Enhanced Input mapping-context priority the C++ adds, in one place (higher wins a shared key).
// Each context and its priority has its row in docs/Design/InputMap.md ("Mapping contexts").

#pragma once

#include "CoreMinimal.h"

namespace WoRInputPriority
{
	constexpr int32 EXPLORATION = 0;

	constexpr int32 COMBAT = 0;

	constexpr int32 COMBAT_MENU_KEYS = COMBAT + 1;

	static_assert(COMBAT_MENU_KEYS > COMBAT, "the combat menu keys must win a key the combat context also maps");

	constexpr int32 JOIN_REQUEST_CARD = COMBAT_MENU_KEYS + 1;

	constexpr int32 FIELD_KEYS = EXPLORATION + 1;

	constexpr int32 FIELD_WHEEL = FIELD_KEYS + 1;
}
