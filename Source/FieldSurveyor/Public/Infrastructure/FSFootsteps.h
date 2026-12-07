#pragma once

#include "CoreMinimal.h"

// Tells the Survey Tablet in the local player's hands of each footfall the game plays, so its sway
// keeps step with the walk (FFSHandSway::FootDown). It hooks AFGCharacterBase::PlayFootstepEffect
// through SML, which hooks only in the packaged game: in the editor the sway runs on the walk's
// speed alone.
class FIELDSURVEYOR_API FFSFootsteps
{
public:
	static void Listen();
};
