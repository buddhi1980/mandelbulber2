/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2019 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
 * Classic Mandelbulb fractal.
 * @reference http://www.fractalforums.com/3d-fractal-generation/true-3d-mandlebrot-type-fractal/
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalMandelbulb::cFractalMandelbulb() : cAbstractFractal()
{
	nameInComboBox = "Mandelbulb";
	internalName = "mandelbulb";
	internalID = fractal::mandelbulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalMandelbulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	// if (aux.r < 1e-21) aux.r = 1e-21;
	const double power = fractal->bulb.power;
	if ((power == 8.0 || power == 9.0) && fractal->bulb.alphaAngleOffset == 0.0
			&& fractal->bulb.betaAngleOffset == 0.0)
	{
		// a.xy and a.zw hold (cos, sin) of the two angles. Multiplying them as complex numbers adds the
		// angles, so three squarings give 8 * angle without trigonometric functions.
		const double rxy = sqrt(z.x * z.x + z.y * z.y);
		CVector4 a = CVector4(rxy / aux.r, z.z / aux.r, 1.0, 0.0);
		if (rxy > 0.0)
		{
			a.z = z.x / rxy;
			a.w = z.y / rxy;
		}
		const CVector4 b = a;
		for (int n = 0; n < 3; n++)
		{
			a = CVector4(a.x * a.x - a.y * a.y, 2.0 * a.x * a.y, a.z * a.z - a.w * a.w, 2.0 * a.z * a.w);
		}
		const double r2 = aux.r * aux.r;
		double rp = r2 * r2 * r2 * aux.r;
		if (power == 9.0)
		{
			a = CVector4(
				a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x, a.z * b.z - a.w * b.w, a.z * b.w + a.w * b.z);
			rp *= aux.r;
		}
		aux.DE = (rp * aux.DE) * power + 1.0;
		rp *= aux.r;
		z.x = a.x * a.z * rp;
		z.y = a.x * a.w * rp;
		z.z = a.y * rp;
	}
	else
	{
		const double th0 = asin(z.z / aux.r) + fractal->bulb.betaAngleOffset;
		const double ph0 = atan2(z.y, z.x) + fractal->bulb.alphaAngleOffset;
		double rp = pow(aux.r, fractal->bulb.power - 1.0);
		const double th = th0 * fractal->bulb.power;
		const double ph = ph0 * fractal->bulb.power;
		const double cth = cos(th);
		aux.DE = (rp * aux.DE) * fractal->bulb.power + 1.0;
		rp *= aux.r;
		z.x = cth * cos(ph) * rp;
		z.y = cth * sin(ph) * rp;
		z.z = sin(th) * rp;
	}
}
