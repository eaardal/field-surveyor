// The Survey Tablet's sway in the hand as the player walks.

#include "Presentation/FSHandSway.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Walks at the speed for the time, in frames of a 60th of a second.
	void Walk(FFSHandSway& Sway, double Seconds, double Speed, bool bOnGround = true)
	{
		for (double Done = 0.0; Done < Seconds; Done += 1.0 / 60.0)
		{
			Sway.Advance(1.0 / 60.0, Speed, bOnGround);
		}
	}
}

BEGIN_DEFINE_SPEC(FFSHandSwaySpec, "FieldSurveyor.HandSway",
                  EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFSHandSwaySpec)

void FFSHandSwaySpec::Define()
{
	It("keeps step with the walk: faster steps the faster one goes", [this]()
	{
		FFSHandSway Walking;
		FFSHandSway Sprinting;
		Walk(Walking, 2.0, FFSHandSway::WalkSpeed);
		Walk(Sprinting, 2.0, FFSHandSway::SprintSpeed);
		TestTrue(TEXT("about two and a half steps a second at a walk"),
		         FMath::IsNearlyEqual(Walking.Steps() / 2.0, 2.63, 0.05));
		TestTrue(TEXT("more at a sprint"), Sprinting.Steps() > Walking.Steps() * 1.15);
	});

	It("dips at each footfall and swings to either side once a stride", [this]()
	{
		FFSHandSway Sway;
		Walk(Sway, 2.0, FFSHandSway::WalkSpeed);
		// From here, a frame at a time, catch the sway at a footfall and half a step on.
		double LowestAtFootfall = 0.0;
		double MidStep = 0.0;
		double LeftSide = 0.0;
		double RightSide = 0.0;
		for (int32 Frame = 0; Frame < 240; ++Frame)
		{
			Sway.Advance(1.0 / 240.0, FFSHandSway::WalkSpeed, true);
			const double Fraction = Sway.Steps() - FMath::FloorToDouble(Sway.Steps());
			const FVector Offset = Sway.Offset();
			if (Fraction < 0.02 || Fraction > 0.98)
			{
				LowestAtFootfall = FMath::Min(LowestAtFootfall, Offset.Z);
				(static_cast<int64>(FMath::RoundToDouble(Sway.Steps())) % 2 == 0 ? RightSide : LeftSide) = Offset.Y;
			}
			if (FMath::Abs(Fraction - 0.5) < 0.02)
			{
				MidStep = Offset.Z;
			}
		}
		TestTrue(TEXT("down at a footfall"), LowestAtFootfall < -0.4);
		TestTrue(TEXT("level between"), MidStep > -0.1);
		TestTrue(TEXT("to one side on one foot, the other on the other"), RightSide > 0.5 && LeftSide < -0.5);
	});

	It("settles standing still or in the air, to a slow breath", [this]()
	{
		FFSHandSway Sway;
		Walk(Sway, 2.0, FFSHandSway::WalkSpeed);
		FFSHandSway Jumping = Sway;
		Walk(Sway, 2.0, 0.0);
		Walk(Jumping, 2.0, FFSHandSway::WalkSpeed, false);
		TestTrue(TEXT("still"), Sway.Strength() < 0.01);
		TestTrue(TEXT("in the air"), Jumping.Strength() < 0.01);
		TestTrue(TEXT("a breath, no more"), Sway.Offset().Size() < 0.15);
	});

	It("moves its dip onto a footfall the game plays", [this]()
	{
		FFSHandSway Heard;
		Walk(Heard, 1.3, FFSHandSway::WalkSpeed);
		FFSHandSway Unheard = Heard;
		const double Off = FMath::RoundToDouble(Heard.Steps()) - Heard.Steps();
		Heard.FootDown();
		Walk(Heard, 0.5, FFSHandSway::WalkSpeed);
		Walk(Unheard, 0.5, FFSHandSway::WalkSpeed);
		TestTrue(TEXT("moved by what it was off"), FMath::IsNearlyEqual(Heard.Steps() - Unheard.Steps(), Off, 0.01));
	});
}

#endif
