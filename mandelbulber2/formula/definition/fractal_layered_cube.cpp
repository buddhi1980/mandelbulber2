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
 * Layered Cube - 9 of 27 small cubes are kept, and the same is repeated in each of them
 * Every column of small cubes along x, y and z contains exactly one cube which is kept. So the
 * sculpture looks solid from three directions, and is a lattice from all other ones.
 * The distance is the smallest one to the boxes of the last level, found with a search which skips
 * all boxes that are farther than the best one. Far from a box the distance to the box itself is
 * used. The box contains its small cubes, so the distance is never too large.
 * Idea: H. Tsuiki, Does it look square? (Bridges 2007), and Projected images of the Sierpinski
 * tetrahedron and other layered fractal imaginary cubes (2025).
 * Made here: the search and the distance.
 * Related: Menger sponge, which keeps 20 of the 27 small cubes instead of 9.
 * @reference
 * https://archive.bridgesmathart.org/2007/bridges2007-277.pdf
 * https://arxiv.org/abs/2205.13065
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalLayeredCube::cFractalLayeredCube() : cAbstractFractal()
{
	nameInComboBox = "Layered Cube";
	internalName = "layered_cube";
	internalID = fractal::layeredCube;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalLayeredCube::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	// the depth is a real number: with a fraction the cubes of the last level shrink gradually
	double depth = min(max(fractal->transformCommon.scale3, 0.0), 7.0);
	int levels = (int)ceil(depth);
	double grow = levels - depth; // 1: as large as the box of the level before, 0: final size

	// list of the boxes to be searched, the nearest one is the last one
	double listX[64];
	double listY[64];
	double listZ[64];
	double listD[64]; // squared distance
	int listLevel[64];
	int count = 1;

	double sizes[8]; // half of the edges
	sizes[0] = 1.0;
	for (int i = 1; i < 8; i++)
	{
		sizes[i] = sizes[i - 1] / 3.0;
	}

	listX[0] = 0.0;
	listY[0] = 0.0;
	listZ[0] = 0.0;
	listLevel[0] = 0;
	double dx = max(fabs(z.x) - 1.0, 0.0);
	double dy = max(fabs(z.y) - 1.0, 0.0);
	double dz = max(fabs(z.z) - 1.0, 0.0);
	listD[0] = dx * dx + dy * dy + dz * dz;

	double best = 1e20; // squared distance
	double diagonal = 0.0;

	while (count > 0)
	{
		count--;
		double dist = listD[count];
		if (dist >= best) continue;
		double cx = listX[count];
		double cy = listY[count];
		double cz = listZ[count];
		int level = listLevel[count];
		double size = sizes[level];

		if (level == levels || dist > 16.0 * size * size)
		{
			best = dist;
			diagonal = cx + cy + cz;
			continue;
		}

		double third = size / 3.0;
		double step = 2.0 * third;
		int rule = (level % 2 == 0) ? fractal->transformCommon.intA : fractal->transformCommon.intB;
		rule = ((rule % 3) + 3) % 3;
		level++;

		// squared distances along each axis
		double ax[3];
		double ay[3];
		double az[3];
		double shift = 0.0;
		double newSize = third;
		if (level == levels)
		{
			// a small cube which isn't at the middle grows in the direction of the middle first
			shift = grow * step;
			newSize = third + grow * step;
		}
		for (int i = 0; i < 3; i++)
		{
			double side = i - 1.0;
			double middle = side * (step - shift);
			dx = max(fabs(z.x - cx - middle) - newSize, 0.0);
			dy = max(fabs(z.y - cy - middle) - newSize, 0.0);
			dz = max(fabs(z.z - cz - middle) - newSize, 0.0);
			ax[i] = dx * dx;
			ay[i] = dy * dy;
			az[i] = dz * dz;
		}

		int first = count;
		for (int i = 0; i < 3; i++)
		{
			for (int j = 0; j < 3; j++)
			{
				// the sum of the three positions divided by 3 always has the same remainder
				int k = (rule + 6 - i - j) % 3;
				dist = ax[i] + ay[j] + az[k];
				if (dist >= best) continue;

				// sort: the nearest one at the end
				int n = count;
				while (n > first && listD[n - 1] < dist)
				{
					listX[n] = listX[n - 1];
					listY[n] = listY[n - 1];
					listZ[n] = listZ[n - 1];
					listD[n] = listD[n - 1];
					listLevel[n] = listLevel[n - 1];
					n--;
				}
				listX[n] = cx + (i - 1) * step;
				listY[n] = cy + (j - 1) * step;
				listZ[n] = cz + (k - 1) * step;
				listD[n] = dist;
				listLevel[n] = level;
				count++;
			}
		}
	}

	aux.dist = sqrt(best) / aux.DE;

	// color: position along the diagonal of the cube
	aux.color = 12.8 + 4.2 * diagonal;

	// a large z ends the iteration, so that the shape is calculated only once
	z = CVector4(1e10, 0.0, 0.0, 0.0);
}
