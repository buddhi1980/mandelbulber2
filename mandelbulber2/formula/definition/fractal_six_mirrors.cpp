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
 * Six Mirrors - the surface which is left over between reflections in six spheres
 * Three planes form a prism and three spheres close it. The heights of the spheres are the two
 * parameters. All neighbours have the angle pi / 3, so the mirror images fit together without
 * gaps. The points where the images accumulate are a sphere with folds in folds. An inversion
 * makes it finite.
 * The distance is safe: reflections move the point into the space between the mirrors. There the
 * two nearest mirrors that are neighbours make a group with six elements. Every accumulation point
 * is in one of the six images of the four other balls: otherwise it could be moved into the space
 * between the mirrors, where only the corners are such points, and a corner always touches a third
 * mirror. So the nearest of these 24 images limits the distance. The size of the ball around the
 * point which contains no accumulation point is transformed back exactly.
 * Idea: K. Ahara and Y. Araki (2003), and K. Nakamura and K. Ahara, Sphairahedra and
 * three-dimensional fractals (Bridges 2018).
 * Made here: the way the two heights are set and the distance.
 * Related: the Jos Kleinian formulas, which also show limit sets of inversions.
 * @reference
 * https://doi.org/10.1109/CGI.2003.1214471
 * https://archive.bridgesmathart.org/2018/bridges2018-171.html
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalSixMirrors::cFractalSixMirrors() : cAbstractFractal()
{
	nameInComboBox = "Six Mirrors";
	internalName = "six_mirrors";
	internalID = fractal::sixMirrors;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalSixMirrors::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double x = z.x;
	double y = z.y;
	double h = z.z;
	double h1 = fractal->transformCommon.offset02;
	double h2 = fractal->transformCommon.offsetp1;

	// 1 / distance = invScale / (distance after all reflections) + invAdd
	double invScale = 1.0;
	double invAdd = 0.0;
	double dist = 0.0;
	double col = 0.0;

	// planes: direction (mx, my), distance 1/3 from the axis. Balls: centre (mx, my, mz), radius mr
	double mx[6];
	double my[6];
	double mz[6];
	double mr[6];
	// a radius of 0.5 or more would let a ball touch the plane on the other side
	double largest = max(max(h1 * (h1 - h2), h2 * (h2 - h1)), h1 * h2);
	if (largest > 0.32)
	{
		double k = sqrt(0.32 / largest);
		h1 *= k;
		h2 *= k;
	}
	mx[0] = 1.0;
	mx[1] = -0.5;
	mx[2] = -0.5;
	my[0] = 0.0;
	my[1] = 0.8660254038;
	my[2] = -0.8660254038;
	mz[3] = 0.0;
	mz[4] = h1;
	mz[5] = h2;
	mr[3] = 0.3333333333 + 0.5 * h1 * h2;
	mr[4] = 0.3333333333 + 0.5 * h1 * (h1 - h2);
	mr[5] = 0.3333333333 + 0.5 * h2 * (h2 - h1);
	for (int i = 0; i < 3; i++)
	{
		mz[i] = 0.0;
		mr[i] = 0.0;
		mx[i + 3] = (0.6666666667 - mr[i + 3]) * mx[i];
		my[i + 3] = (0.6666666667 - mr[i + 3]) * my[i];
	}

	// Inversion in the sphere with radius 2 around the north pole of the unit sphere. The plane
	// through the balls with height 0 becomes the unit sphere.
	bool finite = fractal->transformCommon.functionEnabled;
	double rr = x * x + y * y + (h - 1.0) * (h - 1.0);
	if (finite)
	{
		rr = max(rr, 1.0e-20);
		double k = 4.0 / rr;
		x *= k;
		y *= k;
		h = (h - 1.0) * k + 2.0 + (h1 + h2) / 3.0;
		invScale = k;
		invAdd = 1.0 / sqrt(rr);
	}

	// reflections until the point is outside of all balls and between the planes
	bool ready = false;
	for (int n = 0; n < 200; n++)
	{
		// the planes repeat everything: whole periods first, then single reflections
		for (int i = 0; i < 3; i++)
		{
			double t = 2.0 * floor(0.5 * (x * mx[i] + y * my[i]) + 0.5);
			x -= t * mx[i];
			y -= t * my[i];
		}
		for (int k = 0; k < 8; k++)
		{
			bool moved = false;
			for (int i = 0; i < 3; i++)
			{
				double t = x * mx[i] + y * my[i] + 0.3333333333;
				if (t < -1.0e-7)
				{
					x -= 2.0 * t * mx[i];
					y -= 2.0 * t * my[i];
					moved = true;
				}
			}
			if (!moved) break;
		}

		ready = true;
		for (int i = 3; i < 6; i++)
		{
			double vx = x - mx[i];
			double vy = y - my[i];
			double vz = h - mz[i];
			double v2 = vx * vx + vy * vy + vz * vz;
			if (v2 < mr[i] * mr[i] * 0.9999999)
			{
				double k = mr[i] * mr[i] / max(v2, 1.0e-20);
				x = mx[i] + vx * k;
				y = my[i] + vy * k;
				h = mz[i] + vz * k;
				invAdd += invScale / sqrt(max(v2, 1.0e-20));
				invScale *= k;
				ready = false;
				// color: first ball and number of inversions
				if (col == 0.0) col = 3.0 * (i - 2);
				col += 0.25;
				break;
			}
		}
		if (ready || invScale > 1.0e12) break;
	}

	if (ready)
	{
		// the two nearest mirrors, i and i + 3 are not neighbours
		double clear[6];
		int first = 0;
		for (int i = 0; i < 6; i++)
		{
			double vx = x - mx[i];
			double vy = y - my[i];
			double vz = h - mz[i];
			if (i < 3)
				clear[i] = x * mx[i] + y * my[i] + 0.3333333333;
			else
				clear[i] = sqrt(vx * vx + vy * vy + vz * vz) - mr[i];
			if (clear[i] < clear[first]) first = i;
		}
		int second = -1;
		for (int i = 0; i < 6; i++)
		{
			if (i != first && i != first + 3 && i != first - 3)
			{
				if (second < 0)
					second = i;
				else if (clear[i] < clear[second])
					second = i;
			}
		}

		// largest value of 1 / distance for the six images of the point
		double worst = 0.0;
		for (int way = 0; way < 2; way++)
		{
			double ix = x;
			double iy = y;
			double iz = h;
			double s = 1.0;
			double a = 0.0;
			for (int k = 0; k < 4 - way; k++)
			{
				if (k > 0)
				{
					int m = ((k + way) % 2 == 1) ? first : second;
					if (m < 3)
					{
						double t = 2.0 * (ix * mx[m] + iy * my[m] + 0.3333333333);
						ix -= t * mx[m];
						iy -= t * my[m];
					}
					else
					{
						double vx = ix - mx[m];
						double vy = iy - my[m];
						double vz = iz - mz[m];
						double v2 = max(vx * vx + vy * vy + vz * vz, 1.0e-20);
						double q = mr[m] * mr[m] / v2;
						ix = mx[m] + vx * q;
						iy = my[m] + vy * q;
						iz = mz[m] + vz * q;
						a += s / sqrt(v2);
						s *= q;
					}
				}
				for (int i = 0; i < 6; i++)
				{
					if (i != first && i != second)
					{
						double d;
						if (i < 3)
						{
							d = ix * mx[i] + iy * my[i] + 0.3333333333;
						}
						else
						{
							double vx = ix - mx[i];
							double vy = iy - my[i];
							double vz = iz - mz[i];
							d = sqrt(vx * vx + vy * vy + vz * vz) - mr[i];
						}
						worst = max(worst, s / max(d, 1.0e-20) + a);
					}
				}
			}
		}
		dist = 1.0 / (invScale * worst + invAdd);
	}
	// far away the whole shape is inside of a ball
	if (finite) dist = max(dist, sqrt(z.x * z.x + z.y * z.y + z.z * z.z) - 3.0);

	aux.dist = min(aux.dist, dist / aux.DE);
	aux.color = 1.0 + col;

	// one evaluation is enough: the point is moved behind the bailout radius
	z.x = 1000.0;
	z.y = 0.0;
	z.z = 0.0;
}
