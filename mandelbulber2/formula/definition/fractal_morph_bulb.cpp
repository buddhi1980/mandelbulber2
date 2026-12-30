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
 * Morph Bulb - bulb which changes gradually between w^5 and the symmetry of an octahedron
 * The direction of z becomes one complex number w = (X + i * Y) / (1 + Z)
 * (stereographic projection). A rational function R(w) gives the new direction, the way back is
 * the one of w = (X + i * Y) / (1 - Z). So R(w) = w would mirror the height. The map of directions
 * has no poles and no seams.
 * R(w) = w * (w^4 + b * w^2 + a) / (a * w^4 - b * w^2 + 1)
 * a = 0, b = 0 is the plain power 5, a = -5, b = 0 the octahedron of the Platonic Bulb.
 * z = r ^ power * R(direction) + C
 * The map of directions is conformal, its exact stretch goes into the derivative. Far away the
 * first iteration makes the derivative larger, otherwise the logarithmic distance would be too
 * large there.
 * Idea: map by C. Houghton, N. Manton and P. Sutcliffe, Rational maps, monopoles and skyrmions
 * (1997), equation 3.11.
 * Made here: the bulb with this map, with a and b as controls for animations.
 * Related: the Riemann sphere formulas by msltoe and Hobold, which use the same way over the
 * complex plane. The first rational function in a bulb which we found is from the thread by Tglad,
 * DarkBeam and knighty (2015).
 * @reference
 * https://arxiv.org/abs/hep-th/9705151
 * https://web.archive.org/web/20171029015815/http://www.fractalforums.com/the-3d-mandelbulb/2d-conformal-formula-suggestion/
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalMorphBulb::cFractalMorphBulb() : cAbstractFractal()
{
	nameInComboBox = "Morph Bulb";
	internalName = "morph_bulb";
	internalID = fractal::morphBulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalMorphBulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double rr = z.x * z.x + z.y * z.y + z.z * z.z;
	double r = sqrt(rr);
	double a = fractal->transformCommon.scale3;
	double b = fractal->transformCommon.scale4;
	double power = fractal->transformCommon.scale5;

	// direction as a complex number w = re + i * im
	double re = 0.0;
	double im = 0.0;
	double side = 1.0; // -1.0 in the lower half
	if (r > 1.0e-15)
	{
		double x = z.x / r;
		double y = z.y / r;
		double h = z.z / r;
		// The function has the symmetry R(i / w) = i / R(w). It turns the lower half to the upper
		// half, so there is no pole and |w| is never larger than one.
		double k = 1.0 / (1.0 + fabs(h));
		re = x * k;
		im = y * k;
		if (h < 0.0)
		{
			side = -1.0;
			re = y * k;
			im = x * k;
		}
	}

	// numerator N = w * p and denominator D of the function
	double w2Re = re * re - im * im;
	double w2Im = 2.0 * re * im;
	double w4Re = w2Re * w2Re - w2Im * w2Im;
	double w4Im = 2.0 * w2Re * w2Im;
	double pRe = w4Re + b * w2Re + a;
	double pIm = w4Im + b * w2Im;
	double nRe = re * pRe - im * pIm;
	double nIm = re * pIm + im * pRe;
	double dRe = a * w4Re - b * w2Re + 1.0;
	double dIm = a * w4Im - b * w2Im;
	// J = N' * D - N * D'
	double fRe = 5.0 * w4Re + 3.0 * b * w2Re + a;
	double fIm = 5.0 * w4Im + 3.0 * b * w2Im;
	double gRe = 4.0 * a * w4Re - 2.0 * b * w2Re;
	double gIm = 4.0 * a * w4Im - 2.0 * b * w2Im;
	double jRe = fRe * dRe - fIm * dIm - pRe * gRe + pIm * gIm;
	double jIm = fRe * dIm + fIm * dRe - pRe * gIm - pIm * gRe;

	// back to a direction on the sphere
	double nn = nRe * nRe + nIm * nIm;
	double dd = dRe * dRe + dIm * dIm;
	double sum = nn + dd;
	double inv = (sum > 1.0e-30) ? 1.0 / sum : 0.0; // 0.0 where both are 0
	double newX = 2.0 * (nRe * dRe + nIm * dIm) * inv;
	double newY = 2.0 * (nIm * dRe - nRe * dIm) * inv;
	double newZ = (nn - dd) * inv;
	if (side < 0.0)
	{
		double temp = newX;
		newX = newY;
		newY = temp;
		newZ = -newZ;
	}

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
