#pragma once

#include "CoreMinimal.h"

// How a hand-held thing sways as its holder walks: a dip at every footfall and a swing from side to
// side once a stride, as big as the walk is fast, and a slow breath at rest. Its phase runs with the
// distance walked, each step a little longer the faster one goes, so its tempo follows the walk's;
// a footfall the game plays (FootDown) pulls the dip onto it.
class FIELDSURVEYOR_API FFSHandSway
{
public:
	// The player's speeds as the game sets them (cm/s): walking and sprinting.
	static constexpr double WalkSpeed = 500.0;
	static constexpr double SprintSpeed = 900.0;

	// How long a step is at a speed (cm): 190 at a walk, 280 at a sprint, shorter when slower.
	static double StepLength(double Speed);

	// Moves on by the time, at the speed along the ground. Off the ground, the sway settles.
	void Advance(double DeltaSeconds, double GroundSpeed, bool bOnGround);
	// A foot came down just now: the dip moves onto it over the next moments.
	void FootDown();

	// Where the held thing moves from its rest (cm: forward, right, up), and how it turns.
	FVector Offset() const;
	FRotator Turn() const;

	// Steps walked: a whole number at each footfall's lowest point.
	double Steps() const { return Phase; }
	// 0 at rest, 1 at a walk, up to 1.6 at a sprint.
	double Strength() const { return Amount; }

private:
	double Phase = 0.0;
	double Amount = 0.0;
	double Seconds = 0.0;
	// Steps still to move the phase by, towards the last footfall.
	double Correction = 0.0;
};
