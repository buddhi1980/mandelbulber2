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
 * Platonic Bulb - bulb with the symmetry of a tetrahedron, cube, octahedron, dodecahedron or
 * icosahedron
 * The direction of z becomes one complex number w = (X + i * Y) / (1 + Z)
 * (stereographic projection). A rational function R(w) gives the new direction, the way back is
 * the one of w = (X + i * Y) / (1 - Z). So R(w) = w would mirror the height. The map of directions
 * has no poles and no seams.
 * Each solid has its own function. Turning the input by a symmetry of the solid only turns the
 * output:
 * tetrahedron (w^3 - i * sqrt(3) * w) / (i * sqrt(3) * w^2 - 1)
 * cube (w^4 + 2 * i * sqrt(3) * w^2 + 1) / (w^4 - 2 * i * sqrt(3) * w^2 + 1)
 * octahedron (w^5 - 5 * w) / (1 - 5 * w^4)
 * dodecahedron (w^7 - 7 * w^5 - 7 * w^2 - 1) / (w^7 + 7 * w^5 - 7 * w^2 + 1)
 * icosahedron (w^11 + 66 * w^6 - 11 * w) / (11 * w^10 + 66 * w^5 - 1)
 * z = r ^ power * R(direction) + C, with the opposite direction for the icosahedron
 * The map of directions is conformal, its exact stretch goes into the derivative. Far away the
 * first iteration makes the derivative larger, otherwise the logarithmic distance would be too
 * large there.
 * Idea: maps by P. Doyle and C. McMullen, Solving the quintic by iteration (1989), and C.
 * Houghton, N. Manton and P. Sutcliffe, Rational maps, monopoles and skyrmions (1997). The cube
 * uses the tetrahedral wrapping map by Tom Lowe (Tglad, 2015) on a rotated input sphere.
 * Made here: the five presets, the settings for the radius and the distance estimate.
 * Related: the Riemann sphere formulas by msltoe and Hobold, which use the same way over the
 * complex plane.
 * @reference
 * https://doi.org/10.1007/BF02392735
 * https://arxiv.org/abs/hep-th/9705151
 * https://tglad.blogspot.com/2015/02/tetrahedral-wrapping-function.html
 * https://web.archive.org/web/20171029015815/http://www.fractalforums.com/the-3d-mandelbulb/2d-conformal-formula-suggestion/
 */

#include "all_fractal_definitions.h"

#include "src/fractal.h"

cFractalPlatonicBulb::cFractalPlatonicBulb() : cAbstractFractal()
{
	nameInComboBox = "Platonic Bulb";
	internalName = "platonic_bulb";
	internalID = fractal::platonicBulb;
	DEType = analyticDEType;
	DEFunctionType = logarithmicDEFunction;
	cpixelAddition = cpixelEnabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLogarithmic;
	coloringFunction = coloringFunctionDefault;
}

void cFractalPlatonicBulb::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double rr = z.x * z.x + z.y * z.y + z.z * z.z;
	double r = sqrt(rr);
	enumMulti_combo5 solid = fractal->combo5.combo5;
	bool cube = (solid == multi_combo5_type2);

	// degree of the function, also the natural power of the solid (but two for the icosahedron)
	double degree = 3.0;
	if (cube) degree = 4.0;
	if (solid == multi_combo5_type3) degree = 5.0;
	if (solid == multi_combo5_type4) degree = 7.0;
	if (solid == multi_combo5_type5) degree = 11.0;
	bool fiveFold = degree > 6.0;
	double power = fractal->transformCommon.offset0;
	if (power < 1.0) power = (degree > 10.0) ? 2.0 : degree;

	// direction as a complex number w = re + i * im
	double re = 0.0;
	double im = 0.0;
	double side = 1.0; // -1.0 in the lower half
	if (r > 1.0e-15)
	{
		double x = z.x / r;
		double y = z.y / r;
		double h = z.z / r;
		// The lower half is turned to the upper half by a symmetry of the solid, so there is no pole
		// and |w| is never larger than one.
		if (h < 0.0) side = -1.0;
		double k = 1.0 / (1.0 + fabs(h));
		re = x * k;
		im = y * k;
		if (fiveFold)
			re *= side;
		else
			im *= side;
	}

	// numerator and denominator of the function
	double w2Re = re * re - im * im;
	double w2Im = 2.0 * re * im;
	double w4Re = w2Re * w2Re - w2Im * w2Im;
	double w4Im = 2.0 * w2Re * w2Im;
	double nRe, nIm, dRe, dIm;
	// N' * D - N * D', only needed when the power is smaller than the degree
	double jRe = 0.0;
	double jIm = 0.0;
	if (!fiveFold)
	{
		if (solid == multi_combo5_type3)
		{
			nRe = re * (w4Re - 5.0) - im * w4Im;
			nIm = re * w4Im + im * (w4Re - 5.0);
			dRe = 1.0 - 5.0 * w4Re;
			dIm = -5.0 * w4Im;
			jRe = 5.0 * (w4Re * w4Re - w4Im * w4Im + 14.0 * w4Re + 1.0);
			jIm = 5.0 * (2.0 * w4Re * w4Im + 14.0 * w4Im);
		}
		else if (cube)
		{
			double k = 2.0 * SQRT_3;
			nRe = w4Re + 1.0 - k * w2Im;
			nIm = w4Im + k * w2Re;
			dRe = w4Re + 1.0 + k * w2Im;
			dIm = w4Im - k * w2Re;
			jRe = 4.0 * k * (re * (1.0 - w4Re) + im * w4Im);
			jIm = 4.0 * k * (im * (1.0 - w4Re) - re * w4Im);
		}
		else
		{
			nRe = re * w2Re - im * (w2Im - SQRT_3);
			nIm = re * (w2Im - SQRT_3) + im * w2Re;
			dRe = -SQRT_3 * w2Im - 1.0;
			dIm = SQRT_3 * w2Re;
			jRe = SQRT_3 * (w4Re + 1.0 - 2.0 * SQRT_3 * w2Im);
			jIm = SQRT_3 * (w4Im + 2.0 * SQRT_3 * w2Re);
		}
	}
	else
	{
		double w5Re = w4Re * re - w4Im * im;
		double w5Im = w4Re * im + w4Im * re;
		double w10Re = w5Re * w5Re - w5Im * w5Im;
		double w10Im = 2.0 * w5Re * w5Im;
		if (solid == multi_combo5_type4)
		{
			double w7Re = w5Re * w2Re - w5Im * w2Im;
			double w7Im = w5Re * w2Im + w5Im * w2Re;
			nRe = w7Re - 7.0 * w5Re - 7.0 * w2Re - 1.0;
			nIm = w7Im - 7.0 * w5Im - 7.0 * w2Im;
			dRe = w7Re + 7.0 * w5Re - 7.0 * w2Re + 1.0;
			dIm = w7Im + 7.0 * w5Im - 7.0 * w2Im;
			double qRe = w10Re + 11.0 * w5Re - 1.0;
			double qIm = w10Im + 11.0 * w5Im;
			jRe = 28.0 * (re * qRe - im * qIm);
			jIm = 28.0 * (re * qIm + im * qRe);
		}
		else
		{
			double qRe = w10Re + 66.0 * w5Re - 11.0;
			double qIm = w10Im + 66.0 * w5Im;
			nRe = re * qRe - im * qIm;
			nIm = re * qIm + im * qRe;
			dRe = 11.0 * w10Re + 66.0 * w5Re - 1.0;
			dIm = 11.0 * w10Im + 66.0 * w5Im;
			// w^20 - 228 * w^15 + 494 * w^10 + 228 * w^5 + 1
			double pRe = w10Re - 228.0 * w5Re + 494.0;
			double pIm = w10Im - 228.0 * w5Im;
			jRe = 11.0 * (pRe * w10Re - pIm * w10Im + 228.0 * w5Re + 1.0);
			jIm = 11.0 * (pRe * w10Im + pIm * w10Re + 228.0 * w5Im);
		}
	}

	// back to a direction on the sphere
	double nn = nRe * nRe + nIm * nIm;
	double dd = dRe * dRe + dIm * dIm;
	double sum = nn + dd;
	double inv = (sum > 1.0e-30) ? 1.0 / sum : 0.0; // 0.0 where both are 0
	double newX = 2.0 * (nRe * dRe + nIm * dIm) * inv;
	double newY = 2.0 * (nIm * dRe - nRe * dIm) * inv;
	double newZ = (nn - dd) * inv;
	if (fiveFold)
	{
		newX *= side;
		newZ *= side;
	}
	else if (!cube) // both halves are equal for the cube
	{
		newY *= side;
		newZ *= side;
	}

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

	// The direction map is conformal. It stretches lengths by
	// |N' * D - N * D'| * (1 + |w|^2) / (|N|^2 + |D|^2), which is never larger than the degree.
	double stretch = power;
	if (power < degree)
		stretch = max(power, sqrt(jRe * jRe + jIm * jIm) * (1.0 + re * re + im * im) * inv);

	// The icosahedron uses the opposite direction. The original one gives a small ball with thin
	// arms.
	double direction = (degree > 10.0) ? -1.0 : 1.0;
	if (fractal->transformCommon.functionEnabledFalse) direction = -direction;

	// Far away from the shape 0.5 * r * log(r) / DE is larger than the real distance. The first
	// iteration makes DE larger there, like the limit for 2D Julia sets (Koebe 1/4 theorem).
	if (aux.i == 0 && r > 1.5) aux.DE *= max(1.0, log(r) / (1.0 - 1.0 / (r * r)));
	double rPower = (r > 1.0e-15) ? pow(r, power - 1.0) : 0.0;
	aux.DE = aux.DE * rPower * stretch + 1.0;
	rPower *= r * direction;
	z.x = newX * rPower;
	z.y = newY * rPower;
	z.z = newZ * rPower;
}
