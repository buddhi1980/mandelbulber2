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
 * Lattes Bulb - bulb from a Lattes map, the doubling of a point on a square torus
 * The direction of z becomes one complex number w = (X + i * Y) / (1 + Z)
 * (stereographic projection). A rational function R(w) gives the new direction, the way back is
 * the one of w = (X + i * Y) / (1 - Z). So R(w) = w would mirror the height. The map of directions
 * has no poles and no seams.
 * R(w) = (w^2 + 1)^2 / (4 * w * (w^2 - 1)), its Julia set is the whole sphere
 * z = r ^ power * R(direction) + C
 * The map of directions is conformal, its exact stretch goes into the derivative. Far away the
 * first iteration makes the derivative larger, otherwise the logarithmic distance would be too
 * large there.
 * Idea: E. Schroeder (1871), and S. Lattes (1918), see J. Milnor, On Lattes maps (2004). A close
 * relative is the dihedral fractal by Tglad (2015).
 * Made here: the bulb with the doubling map.
 * Related: the Riemann sphere formulas by msltoe and Hobold, which use the same way over the
 * complex plane.
 * @reference
 * https://doi.org/10.1007/BF01443992
 * https://arxiv.org/abs/math/0402147
 * https://web.archive.org/web/20171029015815/http://www.fractalforums.com/the-3d-mandelbulb/2d-conformal-formula-suggestion/
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalLattesBulb::cFractalLattesBulb() : cAbstractFractal()
{
	nameInComboBox = "Lattes Bulb";
	internalName = "lattes_bulb";
	internalID = fractal::lattesBulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalLattesBulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double rr = z.x * z.x + z.y * z.y + z.z * z.z;
	double r = sqrt(rr);
	double power = fractal->transformCommon.scale3;

	// direction as a complex number w = re + i * im
	double re = 0.0;
	double im = 0.0;
	double side = 1.0; // -1.0 in the lower half
	if (r > 1.0e-15)
	{
		double x = z.x / r;
		double y = z.y / r;
		double h = z.z / r;
		// The function has the symmetry R(1 / w) = -R(w). It turns the lower half to the upper
		// half, so there is no pole and |w| is never larger than one.
		if (h < 0.0) side = -1.0;
		double k = 1.0 / (1.0 + fabs(h));
		re = x * k;
		im = side * y * k;
	}

	// numerator and denominator of the function
	double w2Re = re * re - im * im;
	double w2Im = 2.0 * re * im;
	double pRe = w2Re + 1.0;
	double nRe = pRe * pRe - w2Im * w2Im;
	double nIm = 2.0 * pRe * w2Im;
	double dRe = 4.0 * (re * (w2Re - 1.0) - im * w2Im);
	double dIm = 4.0 * (re * w2Im + im * (w2Re - 1.0));
	// J = N' * D - N * D' = 4 * (w^2 + 1) * (w^4 - 6 * w^2 + 1)
	double qRe = w2Re * w2Re - w2Im * w2Im - 6.0 * w2Re + 1.0;
	double qIm = 2.0 * w2Re * w2Im - 6.0 * w2Im;
	double jRe = 4.0 * (pRe * qRe - w2Im * qIm);
	double jIm = 4.0 * (pRe * qIm + w2Im * qRe);

	// back to a direction on the sphere
	double nn = nRe * nRe + nIm * nIm;
	double dd = dRe * dRe + dIm * dIm;
	double sum = nn + dd;
	double inv = (sum > 1.0e-30) ? 1.0 / sum : 0.0; // 0.0 where both are 0
	double newX = 2.0 * (nRe * dRe + nIm * dIm) * inv;
	double newY = 2.0 * (nIm * dRe - nRe * dIm) * inv;
	double newZ = (nn - dd) * inv;
	newX *= side;
	newY *= side;

	// rotation about an axis
	if (fractal->transformCommon.angleDegA != 0.0)
	{
		double axisX = fractal->transformCommon.vec111.x;
		double axisY = fractal->transformCommon.vec111.y;
		double axisZ = fractal->transformCommon.vec111.z;
		double axisLength = sqrt(axisX * axisX + axisY * axisY + axisZ * axisZ);
		if (axisLength > 0.0)
		{
			axisX /= axisLength;
			axisY /= axisLength;
			axisZ /= axisLength;
			double c = fractal->transformCommon.cosA;
			double s = fractal->transformCommon.sinA;
			double t = (axisX * newX + axisY * newY + axisZ * newZ) * (1.0 - c);
			double rotX = newX * c + (axisY * newZ - axisZ * newY) * s + axisX * t;
			double rotY = newY * c + (axisZ * newX - axisX * newZ) * s + axisY * t;
			double rotZ = newZ * c + (axisX * newY - axisY * newX) * s + axisZ * t;
			newX = rotX;
			newY = rotY;
			newZ = rotZ;
		}
	}

	// The direction map is conformal and this is its stretch, never larger than 4.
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
