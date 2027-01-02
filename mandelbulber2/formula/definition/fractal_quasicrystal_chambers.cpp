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
 * Quasicrystal Chambers - the solid where a sum of plane waves is above a threshold, cut by a
 * sphere. The six wave directions are the fivefold axes of an icosahedron, so the pattern never
 * repeats. Every level adds the same waves with a frequency which is higher by the golden ratio.
 * The phase is a shift along the hidden dimensions of the quasicrystal: chambers open, close and
 * join.
 * The distance is safe: the sum F can't grow faster than by L * d, and not faster than by
 * |gradient F| * d + M * d^2 / 2, because the second derivative is never larger than M. L and M
 * follow from the frequencies, the sum of the squares of the six directions is 2 in all directions
 * of space.
 * Idea: icosahedral waves, see M. Ricker, J. Bachteler and H.-R. Trebin (2001), P. Subramanian and
 * others (2016), and J. Xu and others (2007).
 * Made here: the solid from several levels with one shared phase control, cut by a ball.
 * @reference
 * https://arxiv.org/abs/cond-mat/0111395
 * https://arxiv.org/abs/1602.05361
 * https://doi.org/10.1364/oe.15.004287
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalQuasicrystalChambers::cFractalQuasicrystalChambers() : cAbstractFractal()
{
	nameInComboBox = "Quasicrystal Chambers";
	internalName = "quasicrystal_chambers";
	internalID = fractal::quasicrystalChambers;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalQuasicrystalChambers::FormulaCode(
	CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	const double phi = 1.618033988749895;
	const double c1 = 0.5257311121191336; // components of the unit vectors (0, 1, phi)
	const double c2 = 0.8506508083520399;
	double phase = fractal->transformCommon.offset0;
	double radius = fractal->transformCommon.scale015;

	double r = z.Length();
	double dist = r - radius;
	double color = 10.0 * r / radius;

	if (dist < 0.3 * radius) // farther away the distance to the sphere is enough
	{
		double wave = fractal->transformCommon.scale5;
		double weight = 1.0;
		double sumWeights = 0.0;
		double sum = 0.0;
		double gx = 0.0;
		double gy = 0.0;
		double gz = 0.0;
		double first = 0.0; // bounds of the first and second derivative
		double second = 0.0;

		for (int n = 0; n < fractal->transformCommon.int2; n++)
		{
			double x1 = wave * c1 * z.x;
			double y1 = wave * c1 * z.y;
			double z1 = wave * c1 * z.z;
			double x2 = wave * c2 * z.x;
			double y2 = wave * c2 * z.y;
			double z2 = wave * c2 * z.z;
			double shift1 = z2 - phase * c1;
			double shift2 = z1 + phase * c2;

			double a = y1 + shift1;
			double b = shift1 - y1;
			sum += weight * (cos(a) + cos(b));
			double sa = weight * wave * sin(a);
			double sb = weight * wave * sin(b);
			gy += c1 * (sa - sb);
			gz += c2 * (sa + sb);

			a = x1 + y2;
			b = y2 - x1;
			sum += weight * (cos(a) + cos(b));
			sa = weight * wave * sin(a);
			sb = weight * wave * sin(b);
			gx += c1 * (sa - sb);
			gy += c2 * (sa + sb);

			a = x2 + shift2;
			b = x2 - shift2;
			sum += weight * (cos(a) + cos(b));
			sa = weight * wave * sin(a);
			sb = weight * wave * sin(b);
			gx += c2 * (sa + sb);
			gz += c1 * (sa - sb);

			sumWeights += weight;
			first += weight * fabs(wave);
			second += weight * wave * wave;
			wave *= phi;
			weight *= fractal->transformCommon.scale05;
		}

		if (sumWeights > 0.0)
		{
			double scale = 1.0 / (6.0 * sumWeights);
			double missing = fractal->transformCommon.offsetp1 - sum * scale;
			if (fractal->transformCommon.functionEnabledFalse) missing = -missing; // the other side
			if (missing > 0.0)
			{
				double gradient = scale * sqrt(gx * gx + gy * gy + gz * gz);
				first *= 0.5773502691896258 / sumWeights;
				second /= 3.0 * sumWeights;
				double d = 2.0 * missing / (gradient + sqrt(gradient * gradient + 2.0 * second * missing));
				d = max(d, missing / first);
				dist = max(dist, d);
			}
		}
	}

	// a preceding transform can have changed the scale
	dist /= aux.DE;
	if (dist < aux.dist)
	{
		aux.dist = dist;
		aux.color += color;
	}

	// The shape is complete after one iteration, so leave the loop.
	z.x = 1e16;
}
