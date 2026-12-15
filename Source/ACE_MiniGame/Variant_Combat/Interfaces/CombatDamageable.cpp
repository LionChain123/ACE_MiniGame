// Copyright Epic Games, Inc. All Rights Reserved.


#include "CombatDamageable.h"
#include "GameFramework/Character.h"

void ICombatDamageable::ApplyMeleeHit(float Damage, AActor* DamageCauser, const FHitResult& Hit)
{
	FVector PropImpulse = FVector::ZeroVector;
	if (!Hit.GetActor()->IsA<ACharacter>())
	{
		PropImpulse = -Hit.ImpactNormal * 250.0f + FVector::UpVector * 300.0f;
	}
	ApplyDamage(Damage, DamageCauser, Hit.ImpactPoint, PropImpulse);
}
