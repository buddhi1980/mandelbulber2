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
 * McMullen Bulb - bulb from the map of a complex number to its power plus its inverse power
 * The direction of z becomes one complex number w = (X + i * Y) / (1 + Z)
 * (stereographic projection). A rational function R(w) gives the new direction, the way back is
 * the one of w = (X + i * Y) / (1 - Z). So R(w) = w would mirror the height. The map of directions
 * has no poles and no seams.
 * R(w) = w^n + lambda / w^n
 * z = r ^ power * R(direction) + C
 * The map of directions is conformal, its exact stretch goes into the derivative. Far away the
 * first iteration makes the derivative larger, otherwise the logarithmic distance would be too
 * large there.
 * Idea: maps named after C. McMullen, Automorphisms of rational maps (1988), with equal exponents
 * in R. L. Devaney (2004).
 * Made here: the bulb with free n, lambda and power.
 * Related: the Riemann sphere formulas by msltoe and Hobold, which use the same way over the
 * complex plane. The first rational function in a bulb which we found is from the thread by Tglad,
 * DarkBeam and knighty (2015).
 * @reference
 * https://doi.org/10.1007/978-1-4613-9602-4_3
 * https://doi.org/10.1007/BF02972685
 * https://web.archive.org/web/20171029015815/http://www.fractalforums.com/the-3d-mandelbulb/2d-conformal-formula-suggestion/
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalMcmullenBulb::cFractalMcmullenBulb() : cAbstractFractal()
{
	nameInComboBox = "McMullen Bulb";
	internalName = "mcmullen_bulb";
	internalID = fractal::mcmullenBulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalMcmullenBulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double rr = z.x * z.x + z.y * z.y + z.z * z.z;
	double r = sqrt(rr);
	int n = min(max(fractal->transformCommon.int2, 1), 50);
	double lambdaRe = fractal->transformCommon.offset02;
	double lambdaIm = fractal->transformCommon.offset0;
	double power = fractal->transformCommon.pwr4;

	// direction as a complex number w = re + i * im
	double re = 0.0;
	double im = 0.0;
	double side = 1.0; // -1.0 in the lower half
	if (r > 1.0e-15)
	{
		double x = z.x / r;
		double y = z.y / r;
		double h = z.z / r;
		// The lower half uses 1 / w, so there is no pole and |w| is never larger than one.
		if (h < 0.0) side = -1.0;
		double k = 1.0 / (1.0 + fabs(h));
		re = x * k;
		im = side * y * k;
	}

	// w^(n - 1) and w^n
	double uRe = 1.0;
	double uIm = 0.0;
	for (int j = 1; j < n; j++)
	{
		double temp = uRe * re - uIm * im;
		uIm = uRe * im + uIm * re;
		uRe = temp;
	}
	double wRe = uRe * re - uIm * im;
	double wIm = uRe * im + uIm * re;
	double sRe = wRe * wRe - wIm * wIm;
	double sIm = 2.0 * wRe * wIm;

	// numerator N, denominator D and q from N' * D - N * D' = n * w^(n - 1) * q
	double nRe, nIm, qRe, qIm;
	double dRe = wRe;
	double dIm = wIm;
	if (side > 0.0)
	{
		nRe = sRe + lambdaRe;
		nIm = sIm + lambdaIm;
		qRe = sRe - lambdaRe;
		qIm = sIm - lambdaIm;
		if (lambdaRe == 0.0 && lambdaIm == 0.0)
		{
			// only w^n
			nRe = wRe;
			nIm = wIm;
			dRe = 1.0;
			dIm = 0.0;
			qRe = 1.0;
			qIm = 0.0;
		}
	}
	else
	{
		// 1 / w instead of w
		qRe = lambdaRe * sRe - lambdaIm * sIm - 1.0;
		qIm = lambdaRe * sIm + lambdaIm * sRe;
		nRe = qRe + 2.0;
		nIm = qIm;
	}
	double jRe = n * (uRe * qRe - uIm * qIm);
	double jIm = n * (uRe * qIm + uIm * qRe);

	// back to a direction on the sphere
	double nn = nRe * nRe + nIm * nIm;
	double dd = dRe * dRe + dIm * dIm;
	double sum = nn + dd;
	double inv = (sum > 1.0e-30) ? 1.0 / sum : 0.0; // 0.0 where both are 0
	double newX = 2.0 * (nRe * dRe + nIm * dIm) * inv;
	double newY = 2.0 * (nIm * dRe - nRe * dIm) * inv;
	double newZ = (nn - dd) * inv;

	// The direction map is conformal and this is its stretch.
	double stretch = sqrt(jRe * jRe + jIm * jIm) * (1.0 + re * re + im * im) * inv;

	// Far away from the shape 0.5 * r * log(r) / DE is larger than the real distance. The first
	// iteration makes DE larger there, like the limit for 2D Julia sets (Koebe 1/4 theorem).
	if (aux.i == 0 && r > 1.5) aux.DE *= max(1.0, log(r) / (1.0 - 1.0 / (r * r)));
	double rPower = (r > 1.0e-15) ? pow(r, power - 1.0) : 0.0;
	aux.DE = aux.DE * rPower * max(power, stretch) + 1.0;
	rPower *= r;
	z.x = newX * rPower;
	z.y = newY * rPower;
	z.z = newZ * rPower;
}
