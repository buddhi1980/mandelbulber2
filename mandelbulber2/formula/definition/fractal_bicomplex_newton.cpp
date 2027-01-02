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
 * Bicomplex Newton Chambers - Newton's method for u^3 = 1 with bicomplex numbers
 * A bicomplex number is the same as two complex numbers, here x - cut + i * (y + z) and
 * x + cut + i * (y - z). Newton's method goes to one of three roots for each of them. The solid
 * contains the points where both go to the selected roots. The set goes on forever, a ball with
 * the chosen radius cuts it off: this is the smooth round side.
 * The distance is safe. In the basin of a root the logarithm of the distance to the root,
 * corrected for the number of iterations, is the logarithm of a conformal map of this part of the
 * basin to the unit disk: apart from the roots the only critical point is 0, which never reaches a
 * root. Koebe's 1/4 theorem then gives a disk that is completely inside of the basin. The parts
 * around a root are those with a positive real part of u / root, because the lines between the
 * roots are mirrors. One complex coordinate changes at most sqrt(2) times as fast as the position,
 * so both distances are divided by sqrt(2).
 * Idea: F. Maggioli, D. Baieri, S. Melzi and E. Rodola, Newton's fractals on surfaces via
 * bicomplex algebra (2022).
 * Made here: the controls for the two roots, the cut and the distance estimate.
 * Related: Newton Pow3.
 * @reference
 * https://doi.org/10.1145/3532719.3543211
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalBicomplexNewton::cFractalBicomplexNewton() : cAbstractFractal()
{
	nameInComboBox = "Bicomplex Newton Chambers";
	internalName = "bicomplex_newton";
	internalID = fractal::bicomplexNewton;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalBicomplexNewton::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double r = sqrt(z.x * z.x + z.y * z.y + z.z * z.z);
	double dist = r - fractal->transformCommon.offset105;
	double col = 0.0;

	if (dist < 0.1)
	{
		double cut = fractal->transformCommon.scale025;
		int rootA = abs(fractal->transformCommon.intA) % 3;
		int rootB = abs(fractal->transformCommon.int1) % 3;
		double rootsY[3];
		rootsY[0] = 0.0;
		rootsY[1] = 0.8660254038;
		rootsY[2] = -0.8660254038;

		for (int channel = 0; channel < 2; channel++)
		{
			double x = (channel == 0) ? z.x - cut : z.x + cut;
			double y = (channel == 0) ? z.y + z.z : z.y - z.z;
			int selected = (channel == 0) ? rootA : rootB;

			double derivative = 1.0;
			int last[3]; // number of iterations until the point stays on the side of the root
			last[0] = 0;
			last[1] = 0;
			last[2] = 0;
			int found = -1;
			double e = 1.0;
			int n;
			for (n = 0; n < 100; n++)
			{
				for (int k = 0; k < 3; k++)
				{
					double rootX = (k == 0) ? 1.0 : -0.5;
					if (x * rootX + y * rootsY[k] <= 0.0) last[k] = n + 1;
					double ex = x - rootX;
					double ey = y - rootsY[k];
					double e2 = ex * ex + ey * ey;
					if (e2 < 1.0e-4)
					{
						found = k;
						e = sqrt(e2);
					}
				}
				if (found >= 0) break;

				double r2 = x * x + y * y;
				if (r2 < 1.0e-12 || derivative > 1.0e12) break;
				// 1 / u^2 and 1 / u^3
				double ix = (x * x - y * y) / (r2 * r2);
				double iy = -2.0 * x * y / (r2 * r2);
				double cx = (ix * x + iy * y) / r2;
				double cy = (iy * x - ix * y) / r2;
				derivative *= 0.6666666667 * sqrt((1.0 - cx) * (1.0 - cx) + cy * cy);
				x = 0.6666666667 * x + 0.3333333333 * ix;
				y = 0.6666666667 * y + 0.3333333333 * iy;
			}

			double d = 0.0;
			if (found >= 0 && found != selected)
			{
				// Koebe: (1 - |f|^2) / (4 * |f'|) with the conformal map f
				double power = pow(0.5, 1.0 * (n - last[found]));
				double logF = power * log(max(e, 1.0e-10));
				double f = exp(logF);
				double df = power * derivative * exp(logF - log(max(e, 1.0e-10)));
				if (logF > -0.01)
					d = -0.5 * logF / df;
				else
					d = 0.25 * (1.0 - f * f) / df;
				d *= 0.69; // 1 / sqrt(2) and 2 % for the end of the iteration
			}
			if (d > dist)
			{
				dist = d;
				col = 4.0 * (channel + 1);
			}
			col += 0.05 * n;
		}
	}

	aux.dist = min(aux.dist, dist / aux.DE);
	aux.color = col;

	// one evaluation is enough: the point is moved behind the bailout radius
	z.x = 1000.0;
	z.y = 0.0;
	z.z = 0.0;
}
