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
 * 3D version of the escape time fractal of f(z) = 1/2 * z * 3 ^ (sin^2(pi * z / 2))
 * The complex number is x + i * sqrt(y^2 + z^2), the angle in the plane yz is multiplied like in
 * the Mandelbulb. The section with the plane xy is the 2D fractal.
 * For whole numbers the function gives z / 2 (even) and 3 / 2 * z (odd).
 * @reference
 * https://github.com/buddhi1980/mandelbulber2/issues/435
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalEscapeTimeSine::cFractalEscapeTimeSine() : cAbstractFractal()
{
	nameInComboBox = "Escape time - sine 3D";
	internalName = "escape_time_sine";
	internalID = fractal::escapeTimeSine;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalEscapeTimeSine::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double re = z.x;
	double im = sqrt(z.y * z.y + z.z * z.z);
	double angle = atan2(z.z, z.y);

	// sin^2(pi * z / 2) = (1 - cos(pi * z)) / 2
	double reAngle = re * M_PI;
	double imAngle = im * M_PI;
	if (imAngle > 10.0) imAngle = 10.0; // the point has escaped, only prevents an overflow
	double ch = cosh(imAngle);
	double sh = sinh(imAngle);
	double cosRe = cos(reAngle) * ch;
	double cosIm = -sin(reAngle) * sh;
	double sinRe = sin(reAngle) * ch;
	double sinIm = cos(reAngle) * sh;

	// 3 ^ w = exp(w * log(3))
	double log3 = log(fractal->transformCommon.scale3);
	double expRe = 0.5 * log3 * (1.0 - cosRe);
	double expIm = -0.5 * log3 * cosIm;
	if (expRe > 30.0) expRe = 30.0;
	double mag = exp(expRe) * fractal->transformCommon.scale05;
	double gRe = mag * cos(expIm);
	double gIm = mag * sin(expIm);

	// derivative: g(z) * (1 + z * log(3) * pi / 2 * sin(pi * z))
	double k = 0.5 * M_PI * log3;
	double dRe = 1.0 + k * (re * sinRe - im * sinIm);
	double dIm = k * (re * sinIm + im * sinRe);
	double derivative = mag * sqrt(dRe * dRe + dIm * dIm);

	// f(z) = z * g(z)
	double newRe = re * gRe - im * gIm;
	double newIm = re * gIm + im * gRe;

	// multiplication of the angle stretches the space around the axis x
	double angleMultiplier = fractal->transformCommon.scale2;
	double stretch = 0.0;
	if (im > 1e-20) stretch = fabs(angleMultiplier * newIm / im);
	if (stretch > derivative) derivative = stretch;
	aux.DE = aux.DE * derivative + 1.0e-15;

	angle *= angleMultiplier;
	z.x = newRe;
	z.y = newIm * cos(angle);
	z.z = newIm * sin(angle);

	z += fractal->transformCommon.offset000;

	// addCpixel
	if (fractal->transformCommon.addCpixelEnabledFalse)
	{
		z += aux.const_c * fractal->transformCommon.constantMultiplierA111;
		aux.DE += 1.0;
	}

	// Analytic DE tweak
	if (fractal->analyticDE.enabledFalse)
		aux.DE = aux.DE * fractal->analyticDE.scale1 + fractal->analyticDE.offset0;
}
