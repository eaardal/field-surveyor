#include "Presentation/FSHandSway.h"

namespace
{
	// How far the sway reaches at a walk.
	constexpr double SwayDipCm = 0.55;
	constexpr double SwaySideCm = 0.8;
	constexpr double SwayRollDegrees = 1.4;
	constexpr double SwayPitchDegrees = 0.8;
	constexpr double SwayYawDegrees = 0.5;
	// A breath at rest: its depth and length.
	constexpr double BreathCm = 0.12;
	constexpr double BreathSeconds = 4.2;
	// How fast the sway grows and settles, and how fast a footfall pulls the phase (per second).
	constexpr double SwayEase = 6.0;
	constexpr double FootfallPull = 10.0;
	constexpr double MostStrength = 1.6;
}

double FFSHandSway::StepLength(double Speed)
{
	if (Speed <= WalkSpeed)
	{
		return 120.0 + 0.14 * FMath::Max(Speed, 0.0);
	}
	return FMath::Min(190.0 + (Speed - WalkSpeed) * 90.0 / (SprintSpeed - WalkSpeed), 300.0);
}

void FFSHandSway::Advance(double DeltaSeconds, double GroundSpeed, bool bOnGround)
{
	const double Speed = bOnGround ? FMath::Max(GroundSpeed, 0.0) : 0.0;
	if (Speed > 1.0)
	{
		Phase += Speed * DeltaSeconds / StepLength(Speed);
	}
	const double Pull = Correction * FMath::Min(1.0, DeltaSeconds * FootfallPull);
	Phase += Pull;
	Correction -= Pull;
	const double Target = FMath::Min(Speed / WalkSpeed, MostStrength);
	Amount += (Target - Amount) * FMath::Min(1.0, DeltaSeconds * SwayEase);
	Seconds += DeltaSeconds;
}

void FFSHandSway::FootDown()
{
	if (Amount < 0.2)
	{
		return;
	}
	// Onto the nearest whole step, whichever way is shorter.
	Correction = FMath::RoundToDouble(Phase) - Phase;
}

FVector FFSHandSway::Offset() const
{
	// Lowest at each footfall, twice a stride; out to one side and then the other once a stride.
	const double Dip = 0.5 + 0.5 * FMath::Cos(2.0 * UE_DOUBLE_PI * Phase);
	const double Side = FMath::Cos(UE_DOUBLE_PI * Phase);
	const double Rest = FMath::Max(0.0, 1.0 - Amount);
	const double Breath = FMath::Sin(2.0 * UE_DOUBLE_PI * Seconds / BreathSeconds);
	return FVector(0.0, SwaySideCm * Amount * Side, -SwayDipCm * Amount * Dip + BreathCm * Rest * Breath);
}

FRotator FFSHandSway::Turn() const
{
	const double Dip = 0.5 + 0.5 * FMath::Cos(2.0 * UE_DOUBLE_PI * Phase);
	const double Side = FMath::Cos(UE_DOUBLE_PI * Phase);
	return FRotator(-SwayPitchDegrees * Amount * Dip, SwayYawDegrees * Amount * Side, SwayRollDegrees * Amount * Side);
}
