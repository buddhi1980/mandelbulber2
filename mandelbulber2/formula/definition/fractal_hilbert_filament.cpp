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
 * Hilbert Filament - one closed tube which visits all points of a cubic grid
 * The curve is a closed variant of the 3D Hilbert curve. It turns by 90 degrees at every point of
 * the grid, and the turns can be rounded. The color follows the curve. The part of the curve that
 * belongs to a grid point stays in the cube around this point, and its distance is exact. Farther
 * away than half a grid step only a lower limit is used: half a step, or the distance to a box.
 * The up to 8 points around the position are tested, the nearest cube first. All other cubes are
 * at least half a grid step away, so this is the upper limit of the distance.
 * Idea: D. Hilbert (1891), and the closed 3D pipe by C. H. Sequin (1986).
 * Made here: the table for our closed order of the points, the adjustable turns and the distance
 * near the tube.
 * Related: Knot V2, a tube along another closed curve.
 * @reference
 * https://www2.eecs.berkeley.edu/Pubs/TechRpts/1986/CSD-86-278.pdf
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalHilbertFilament::cFractalHilbertFilament() : cAbstractFractal()
{
	nameInComboBox = "Hilbert Filament";
	internalName = "hilbert_filament";
	internalID = fractal::hilbertFilament;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalHilbertFilament::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int order = min(max(fractal->transformCommon.int3, 1), 7);
	int last = (1 << order) - 1;	 // highest coordinate of the grid
	int points = 1 << (3 * order); // number of the points
	double step = 2.0 / last;			 // grid step, the curve fills the cube from -1 to 1
	double radius = min(max(fractal->transformCommon.offset02, 0.0), 0.45); // in grid steps
	double bend = min(max(fractal->transformCommon.offsetA05, 0.0), 0.5);		// in grid steps

	// far from the cube: distance to the cube
	double dx = max(fabs(z.x) - 1.0, 0.0);
	double dy = max(fabs(z.y) - 1.0, 0.0);
	double dz = max(fabs(z.z) - 1.0, 0.0);
	double outside = sqrt(dx * dx + dy * dy + dz * dz) / step;
	double best = outside;

	if (outside < 0.5)
	{
		best = 0.5;

		double p[3];
		p[0] = (z.x + 1.0) / step;
		p[1] = (z.y + 1.0) / step;
		p[2] = (z.z + 1.0) / step;

		// nearest point of the grid, and the next one in the other direction
		int nearest[3];
		int side[3];
		double same[3];	 // squared distance to the cube of the nearest point, for each axis
		double other[3]; // the same for the next one
		for (int i = 0; i < 3; i++)
		{
			nearest[i] = min(max((int)floor(p[i] + 0.5), 0), last);
			double d = p[i] - nearest[i];
			side[i] = (d < 0.0) ? -1 : 1;
			d = fabs(d);
			same[i] = max(d - 0.5, 0.0) * max(d - 0.5, 0.0);
			other[i] = max(0.5 - d, 0.0) * max(0.5 - d, 0.0);
		}

		for (int corner = 0; corner < 8; corner++)
		{
			int g[3];
			double dist = 0.0;
			bool valid = true;
			for (int i = 0; i < 3; i++)
			{
				bool useOther = ((corner >> i) & 1) == 1;
				g[i] = nearest[i] + (useOther ? side[i] : 0);
				dist += useOther ? other[i] : same[i];
				if (g[i] < 0 || g[i] > last) valid = false;
			}
			if (!valid || dist >= best * best) continue;

			// Position of the grid point in the curve. The cube is divided into 8 octants, which are
			// visited in the order of a Gray code (bits: 4 = x, 2 = y, 1 = z). Each octant contains a
			// smaller open curve from a start corner to an end corner. Both are stored with 3 bits for
			// each octant. The highest level uses other corners, because the whole curve is closed.
			int c[3];
			c[0] = g[0];
			c[1] = g[1];
			c[2] = g[2];
			int index = 0;
			for (int level = order; level >= 1; level--)
			{
				int bit = level - 1;
				int octant = ((c[0] >> bit) << 2) + ((c[1] >> bit) << 1) + (c[2] >> bit);
				int j = octant ^ (octant >> 1) ^ (octant >> 2);
				index = index * 8 + j;
				if (level == 1) break;

				bool closed = (level == order);
				int start = ((closed ? 2699044 : 12269056) >> (3 * j)) & 7;
				int end = ((closed ? 15797 : 9600657) >> (3 * j)) & 7;
				int mask = closed ? ((level == 2) ? 102 : 153) : ((level == 2) ? 126 : 129);
				int axisX = 2 - ((start ^ end) >> 1); // axis of the small curve from start to end
				int low = (axisX == 2) ? 1 : 2;				// the two other ones, sorted by their bits
				int high = (axisX == 0) ? 1 : 0;
				bool swapAxes = ((mask >> j) & 1) == 1;
				int axisZ = swapAxes ? high : low;
				int axisY = swapAxes ? low : high;

				int full = (1 << bit) - 1;
				for (int i = 0; i < 3; i++)
				{
					c[i] = c[i] & full;
					if (((start >> (2 - i)) & 1) == 1) c[i] = full - c[i];
				}
				int newX = c[axisX];
				int newY = c[axisY];
				int newZ = c[axisZ];
				c[0] = newX;
				c[1] = newY;
				c[2] = newZ;
			}

			// directions to the previous and to the next point: the same steps in the other direction
			int before[3];
			int after[3];
			for (int k = 0; k < 2; k++)
			{
				int n = (index + (k == 0 ? points - 1 : 1)) & (points - 1);
				int j = n & 7;
				int octant = j ^ (j >> 1);
				c[0] = octant >> 2;
				c[1] = (octant >> 1) & 1;
				c[2] = octant & 1;
				for (int level = 2; level <= order; level++)
				{
					n = n >> 3;
					j = n & 7;
					octant = j ^ (j >> 1);
					bool closed = (level == order);
					int start = ((closed ? 2699044 : 12269056) >> (3 * j)) & 7;
					int end = ((closed ? 15797 : 9600657) >> (3 * j)) & 7;
					int mask = closed ? ((level == 2) ? 102 : 153) : ((level == 2) ? 126 : 129);
					int axisX = 2 - ((start ^ end) >> 1);
					int low = (axisX == 2) ? 1 : 2;
					int high = (axisX == 0) ? 1 : 0;
					bool swapAxes = ((mask >> j) & 1) == 1;
					int axisZ = swapAxes ? high : low;
					int axisY = swapAxes ? low : high;
					int newX = c[0];
					int newY = c[1];
					int newZ = c[2];
					c[axisX] = newX;
					c[axisY] = newY;
					c[axisZ] = newZ;
					int full = (1 << (level - 1)) - 1;
					for (int i = 0; i < 3; i++)
					{
						if (((start >> (2 - i)) & 1) == 1) c[i] = full - c[i];
						c[i] += ((octant >> (2 - i)) & 1) << (level - 1);
					}
				}
				for (int i = 0; i < 3; i++)
				{
					if (k == 0)
						before[i] = c[i] - g[i];
					else
						after[i] = c[i] - g[i];
				}
			}

			// position in the plane of the turn: u along the previous edge, v along the next one
			double u = 0.0;
			double v = 0.0;
			double square = 0.0;
			for (int i = 0; i < 3; i++)
			{
				double d = p[i] - g[i];
				u += d * before[i];
				v += d * after[i];
				square += d * d;
			}
			double height = max(square - u * u - v * v, 0.0); // squared distance to the plane

			// a quarter of a circle with the radius bend, and a straight line on both sides
			double cu = u - bend;
			double cv = v - bend;
			double halfArc = bend * M_PI_4;
			double position = 0.0; // along the curve, 0 at the middle of the turn
			if (cu <= 0.0 && cv <= 0.0)
			{
				double ring = sqrt(cu * cu + cv * cv) - bend;
				dist = ring * ring;
				if (bend > 0.0 && cu + cv < 0.0) position = (atan2(-cu, -cv) - M_PI_4) * bend;
			}
			else
			{
				double along = min(max(u, v), 0.5);
				double du = max(u, v) - along;
				double dv = min(u, v);
				dist = du * du + dv * dv;
				position = along - bend + halfArc;
				if (u > v) position = -position;
			}
			dist = sqrt(dist + height);
			if (dist < best)
			{
				best = dist;
				position = (index + 0.5 + 0.5 * position / (halfArc + 0.5 - bend)) / points;
				// 25.6 is the length of the palette
				position = position * fractal->transformCommon.scale1 + fractal->transformCommon.offset0;
				aux.color = 25.6 * (position - floor(position));
			}
		}
	}

	aux.dist = (best - radius) * step / aux.DE;

	// a large z ends the iteration, so that the shape is calculated only once
	z = CVector4(1e10, 0.0, 0.0, 0.0);
}
