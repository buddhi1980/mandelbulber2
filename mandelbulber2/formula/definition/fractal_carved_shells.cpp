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
 * Carved Shells - spherical shells inside each other with holes from the map
 * (w^3 + lambda / w^3) / 2. The direction of a point is a complex number w. The outer shell is
 * removed where the third iteration of the map is larger than the limit, the next shell where the
 * second one is, and so on. So each hole of a shell comes back several times, and smaller, in the
 * next larger shell.
 * The distance is safe: on the way to a hole the stretch of the map is at most its value at the
 * point plus a constant times the angle, and never more than its maximum. Both constants depend
 * only on |lambda|. They were calculated on a grid, the tables are 3 % larger. The angle to the
 * edge of the hole is calculated backwards through the iterations, then the distance to the shell
 * is exact.
 * Idea: map after C. McMullen (1988), and W. Qiu, F. Yang and Y. Yin (2018). Shells with rational
 * maps are known from N. Manton and B. Piette (2000).
 * Made here: a different step of the map for each shell, used as holes.
 * @reference
 * https://doi.org/10.1007/978-1-4613-9602-4_3
 * https://doi.org/10.1007/s11425-016-9228-x
 * https://arxiv.org/abs/hep-th/0008110
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalCarvedShells::cFractalCarvedShells() : cAbstractFractal()
{
	nameInComboBox = "Carved Shells";
	internalName = "carved_shells";
	internalID = fractal::carvedShells;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalCarvedShells::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int shells = fractal->transformCommon.int3;
	if (shells < 1) shells = 1;
	if (shells > 6) shells = 6;
	double spacing = fractal->transformCommon.offset02;
	double halfThickness = 0.5 * fabs(fractal->transformCommon.offsetp05);

	double r = sqrt(z.x * z.x + z.y * z.y + z.z * z.z);
	double dist = r - 1.0 - halfThickness;
	double col = 0.0;

	if (dist < 0.1)
	{
		dist = 1.0e20;
		// lambda, its size is limited to the range of the tables
		double lx = fractal->transformCommon.offset010.x;
		double ly = fractal->transformCommon.offset010.y;
		double ll = sqrt(lx * lx + ly * ly);
		if (ll < 1.0e-10)
		{
			lx = 0.0625;
			ly = 0.0;
			ll = 0.0625;
		}
		double limited = min(max(ll, 0.0625), 4.0);
		lx *= limited / ll;
		ly *= limited / ll;

		// largest stretch and largest change of the stretch for |lambda| = 2 ^ (-4 + 0.5 * n)
		const double tableS[13] = {
			5.73, 5.25, 4.87, 4.57, 4.37, 4.33, 4.53, 5.21, 6.18, 7.37, 8.81, 10.56, 12.7};
		const double tableG[13] = {
			17.5, 14.4, 11.9, 10.0, 9.2, 9.4, 10.7, 12.9, 16.4, 21.4, 28.7, 39.4, 55.2};
		double position = (log(limited) / 0.6931471806 + 4.0) * 2.0;
		int n = (int)(floor(position));
		if (n < 0) n = 0;
		if (n > 11) n = 11;
		double part = position - n;
		double maxStretch = tableS[n] + (tableS[n + 1] - tableS[n]) * part;
		double maxChange = tableG[n] + (tableG[n + 1] - tableG[n]) * part;

		// w = u / v, the vector (u, v) has the length one, so there are no poles
		double x = z.x / max(r, 1.0e-20);
		double y = z.y / max(r, 1.0e-20);
		double zn = z.z / max(r, 1.0e-20);
		if (r < 1.0e-20) zn = 1.0;
		double ux;
		double uy;
		double vx;
		double vy;
		double s = sqrt(0.5 * (1.0 + fabs(zn)));
		if (zn >= 0.0)
		{
			ux = s;
			uy = 0.0;
			vx = 0.5 * x / s;
			vy = -0.5 * y / s;
		}
		else
		{
			vx = s;
			vy = 0.0;
			ux = 0.5 * x / s;
			uy = 0.5 * y / s;
		}
		double hole = 2.0 * atan2(1.0, max(fractal->transformCommon.offset2, 1.0e-6));

		double stretch[8];
		for (int i = 0; i < shells; i++)
		{
			// squares and cubes of u and v
			double u2x = ux * ux - uy * uy;
			double u2y = 2.0 * ux * uy;
			double v2x = vx * vx - vy * vy;
			double v2y = 2.0 * vx * vy;
			double u3x = u2x * ux - u2y * uy;
			double u3y = u2x * uy + u2y * ux;
			double v3x = v2x * vx - v2y * vy;
			double v3y = v2x * vy + v2y * vx;
			double u6x = u3x * u3x - u3y * u3y;
			double u6y = 2.0 * u3x * u3y;
			double v6x = v3x * v3x - v3y * v3y;
			double v6y = 2.0 * v3x * v3y;
			double tx = lx * v6x - ly * v6y;
			double ty = lx * v6y + ly * v6x;
			double jx = u6x - tx;
			double jy = u6y - ty;
			double uv2 = (ux * ux + uy * uy) * (vx * vx + vy * vy);

			ux = 0.5 * (u6x + tx);
			uy = 0.5 * (u6y + ty);
			vx = u3x * v3x - u3y * v3y;
			vy = u3x * v3y + u3y * v3x;
			double norm = ux * ux + uy * uy + vx * vx + vy * vy;
			stretch[i] = min(1.5 * uv2 * sqrt(jx * jx + jy * jy) / norm, maxStretch);
			norm = 1.0 / sqrt(norm);
			ux *= norm;
			uy *= norm;
			vx *= norm;
			vy *= norm;

			// this iteration belongs to one shell
			double radius = 1.0 - spacing * (shells - 1 - i);
			double low = max(radius - halfThickness, 0.0);
			double high = max(radius + halfThickness, 0.0);
			if (max(r - high, low - r) < dist)
			{
				// angle to the edge of the hole, first in the last image, then backwards
				double angle = hole - 2.0 * atan2(sqrt(vx * vx + vy * vy), sqrt(ux * ux + uy * uy));
				if (angle < 0.0) angle = 0.0;
				for (int k = i; k >= 0; k--)
				{
					double a =
						2.0 * angle
						/ (stretch[k] + sqrt(stretch[k] * stretch[k] + 2.0 * maxChange * angle) + 1.0e-20);
					angle = max(a, angle / maxStretch);
				}
				double foot = r;
				if (angle > 0.0) foot = r * cos(min(angle, 1.5));
				foot = min(max(foot, low), high);
				double sinus = sin(0.5 * min(angle, 1.5));
				double d;
				if (angle > 0.0)
					d = sqrt((r - foot) * (r - foot) + 4.0 * r * foot * sinus * sinus);
				else
					d = max(r - high, low - r);
				if (d < dist)
				{
					dist = d;
					col = 1.0 + 3.0 * (shells - 1 - i);
				}
			}
		}
	}

	aux.dist = min(aux.dist, dist / aux.DE);
	aux.color = col;

	// one evaluation is enough: the point is moved behind the bailout radius
	z.x = 1000.0;
	z.y = 0.0;
	z.z = 0.0;
}
