/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2026 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * Hopf Iris - rings of the Hopf fibration, which are linked with each other
 * Each layer consists of rings which are rotated around the x axis. All rings of the Hopf
 * fibration are circles, and two of them are always linked. Several layers with different angles
 * are nested.
 * The distance to the nearest ring is exact.
 * Idea: H. Hopf (1931), circles drawn as in M. Zamboj (2021).
 * Made here: layers whose rings are turned by half a step, and tubes that grow with the ring.
 * Related: Msltoe - Donut, whose rings are arranged around a larger ring.
 * @reference
 * https://doi.org/10.1007/BF01457962
 * https://doi.org/10.1093/jcde/qwab018
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalHopfIris::cFractalHopfIris() : cAbstractFractal()
{
	nameInComboBox = "Hopf Iris";
	internalName = "hopf_iris";
	internalID = fractal::hopfIris;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalHopfIris::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int layers = min(max(fractal->transformCommon.int1, 1), 16);
	int rings = 2 * min(max(fractal->transformCommon.int6, 1), 32);
	double thickness = fractal->transformCommon.offsetp05;

	// rotation from one ring to the next one
	double stepAngle = M_PI_2x / rings;
	double stepCos = cos(stepAngle);
	double stepSin = sin(stepAngle);

	double best = 1e20;
	for (int i = 0; i < layers; i++)
	{
		// angle between the rings and the x axis
		double part = (layers > 1) ? (double)i / (layers - 1) : 0.0;
		double angle = fractal->transformCommon.angle45
									 + (fractal->transformCommon.angle72 - fractal->transformCommon.angle45) * part;
		// with 0 the rings would be infinitely large, with 90 all rings are the same circle
		angle = min(max(angle, 3.0), 90.0) * M_PI_180;
		double s = sin(angle);
		double c = cos(angle);
		double ringRadius = 1.0 / s;
		double center = c / s;
		double tube = thickness * ringRadius;

		// every second layer is rotated by half a step
		double ringCos = (i % 2 == 0) ? 1.0 : cos(0.5 * stepAngle);
		double ringSin = (i % 2 == 0) ? 0.0 : sin(0.5 * stepAngle);

		for (int j = 0; j < rings; j++)
		{
			double y = z.y - center * ringSin;
			double w = z.z - center * ringCos;
			// height above the plane of the ring and distance from its axis
			double height = z.x * s - y * c * ringCos + w * c * ringSin;
			double radial = sqrt(max(z.x * z.x + y * y + w * w - height * height, 0.0)) - ringRadius;
			double dist = sqrt(radial * radial + height * height) - tube;
			if (dist < best)
			{
				best = dist;
				// one color for each layer, which can change from ring to ring
				aux.color = 2.0 + 20.0 * part + 25.6 * fractal->transformCommon.scale0 * j / rings;
			}
			double temp = ringCos * stepCos - ringSin * stepSin;
			ringSin = ringSin * stepCos + ringCos * stepSin;
			ringCos = temp;
		}
	}

	aux.dist = best / aux.DE;

	// a large z ends the iteration, so that the shape is calculated only once
	z = CVector4(1e10, 0.0, 0.0, 0.0);
}
