#pragma once

#include "CoreMinimal.h"

// Where the Survey Map sits in its widget: zoom, pan and which way is up. Map points run 0..1 across
// the world map's bounds, from the north-west corner (0, 0) to the south-east (1, 1); local points
// are the widget's pixels. At zoom 1 the whole map fits the widget's shorter side.
struct FFSMapView
{
	static constexpr double MinZoom = 1.0;
	static constexpr double MaxZoom = 12.0;
	// The Survey Tablet's, held and opened: about 940 m across the 1.0 map's 7.5 km, round the player.
	static constexpr double HandZoom = 8.0;

	double Zoom = 1.0;
	// The map point at the widget's centre.
	FVector2D Centre{0.5, 0.5};
	// The bearing that points up the widget, in degrees clockwise from north: 0 keeps north up.
	// The tablet's glass turns the map so that the way the player faces is up.
	double Heading = 0.0;

	// The map's side, in pixels.
	double Side(const FVector2D& Size) const { return FMath::Min(Size.X, Size.Y) * Zoom; }

	FVector2D ToLocal(const FVector2D& MapPoint, const FVector2D& Size) const
	{
		return Size / 2.0 + Turn((MapPoint - Centre) * Side(Size), -Heading);
	}

	FVector2D ToMap(const FVector2D& Local, const FVector2D& Size) const
	{
		return Centre + Turn(Local - Size / 2.0, Heading) / Side(Size);
	}

	// A direction on the map, as it points on the widget.
	FVector2D ToLocalDirection(const FVector2D& MapDirection) const { return Turn(MapDirection, -Heading); }

	// The vector turned clockwise on the widget (Y grows down) by the angle, as Slate's FQuat2D
	// turns a point by the angle in radians.
	static FVector2D Turn(const FVector2D& Vector, double Degrees)
	{
		if (Degrees == 0.0)
		{
			return Vector;
		}
		double Sin = 0.0;
		double Cos = 1.0;
		FMath::SinCos(&Sin, &Cos, FMath::DegreesToRadians(Degrees));
		return FVector2D(Vector.X * Cos - Vector.Y * Sin, Vector.X * Sin + Vector.Y * Cos);
	}

	// Zooms by the factor, keeping the map point under the local point where it is.
	void ZoomAt(const FVector2D& Local, const FVector2D& Size, double Factor)
	{
		const FVector2D Before = ToMap(Local, Size);
		Zoom = FMath::Clamp(Zoom * Factor, MinZoom, MaxZoom);
		Centre += Before - ToMap(Local, Size);
		KeepOnMap();
	}

	// Drags the map by the local distance.
	void PanBy(const FVector2D& LocalDelta, const FVector2D& Size)
	{
		Centre -= Turn(LocalDelta, Heading) / Side(Size);
		KeepOnMap();
	}

private:
	void KeepOnMap()
	{
		Centre.X = FMath::Clamp(Centre.X, 0.0, 1.0);
		Centre.Y = FMath::Clamp(Centre.Y, 0.0, 1.0);
	}
};
