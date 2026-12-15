// Copyright Epic Games, Inc. All Rights Reserved.

#include "ACE_MiniGameGameMode.h"
#include "DaliyPlayerState.h"

AACE_MiniGameGameMode::AACE_MiniGameGameMode()
{
	PlayerStateClass = ADaliyPlayerState::StaticClass();
}
