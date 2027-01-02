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
 * Twindragon Solid - 3D version of the twindragon, one tile made of two smaller copies of itself
 * The solid is the union of the images of two maps: (x, y, z) -> (y - b t, z - a t, t) with
 * t = (x + 0.5) / 2 or t = (x - 0.5) / 2. With a = b = 0 it is a cube. After n steps it consists
 * of 2^n boxes. They are sheared, so the distance to the planes of the faces is used, which is
 * never larger than the distance to the box. Groups of boxes are skipped when the bounds of the
 * group (calculated in the same way) are farther than the best box. Far from a group its bounds
 * are used instead of the boxes.
 * Idea: G. Gelbrich, Self-affine lattice reptiles with two pieces (1996), and C. Bandt (2010).
 * Made here: the search in a finite number of steps and the distance bound.
 * Related: Kaleidoscopic IFS, whose smaller copies are made by folds.
 * @reference
 * https://doi.org/10.1002/mana.19961780107
 * https://arxiv.org/abs/1002.0710
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalTwindragonSolid::cFractalTwindragonSolid() : cAbstractFractal()
{
	nameInComboBox = "Twindragon Solid";
	internalName = "twindragon_solid";
	internalID = fractal::twindragonSolid;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalTwindragonSolid::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double a = min(max(fractal->transformCommon.scaleNeg1, -1.0), 1.0);
	double b = min(max(fractal->transformCommon.scale1, -1.0), 1.0);
	int depth = min(max(fractal->transformCommon.int8X, 3), 30);
	int leaves = depth - 3; // the last three steps together always give one box

	// The inverse map is M (x, y, z) = (2 z, x + b z, y + a z). The columns of its powers follow each
	// other in one sequence. It is needed for the lengths of the rows.
	double rowX[32]; // length of the rows of the powers of M
	double rowY[32];
	double rowZ[32];
	CVector4 c0 = CVector4(1.0, 0.0, 0.0, 0.0);
	CVector4 c1 = CVector4(0.0, 1.0, 0.0, 0.0);
	CVector4 c2 = CVector4(0.0, 0.0, 1.0, 0.0);
	for (int i = 0; i <= depth; i++)
	{
		rowX[i] = sqrt(c0.x * c0.x + c1.x * c1.x + c2.x * c2.x);
		rowY[i] = sqrt(c0.y * c0.y + c1.y * c1.y + c2.y * c2.y);
		rowZ[i] = sqrt(c0.z * c0.z + c1.z * c1.z + c2.z * c2.z);
		CVector4 next = c2 * a + c1 * b + c0 * 2.0;
		c0 = c1;
		c1 = c2;
		c2 = next;
	}

	// half of the size of the solid along x, y and z, if it has only i steps
	double sizeX[32];
	double sizeY[32];
	double sizeZ[32];
	c0 = CVector4(1.0, 0.0, 0.0, 0.0);
	c1 = CVector4(0.0, 1.0, 0.0, 0.0);
	c2 = CVector4(0.0, 0.0, 1.0, 0.0);
	CVector4 sum = CVector4(0.0, 0.0, 0.0, 0.0);
	for (int i = 0; i <= depth; i++)
	{
		sizeX[i] = sum.x + 0.5 * (fabs(c0.x) + fabs(c1.x) + fabs(c2.x));
		sizeY[i] = sum.y + 0.5 * (fabs(c0.y) + fabs(c1.y) + fabs(c2.y));
		sizeZ[i] = sum.z + 0.5 * (fabs(c0.z) + fabs(c1.z) + fabs(c2.z));
		CVector4 next = (c2 - c1 * a - c0 * b) * 0.5;
		c2 = c1;
		c1 = c0;
		c0 = next;
		sum.x += 0.5 * fabs(c0.x);
		sum.y += 0.5 * fabs(c0.y);
		sum.z += 0.5 * fabs(c0.z);
	}

	double best = 1e20;

	// outside: distance to the box around the solid
	double dx = max(fabs(z.x) - sizeX[depth], 0.0);
	double dy = max(fabs(z.y) - sizeY[depth], 0.0);
	double dz = max(fabs(z.z) - sizeZ[depth], 0.0);
	double outside = sqrt(dx * dx + dy * dy + dz * dz);

	if (outside > 0.3)
	{
		best = outside;
	}
	else
	{
		// list of the groups to be searched, the position is relative to the group and scaled with M
		double listX[32];
		double listY[32];
		double listZ[32];
		double listD[32];
		int listLevel[32];
		int listColor[32];
		int count = 1;
		listX[0] = z.x;
		listY[0] = z.y;
		listZ[0] = z.z;
		listD[0] = -1e20;
		listLevel[0] = 0;
		listColor[0] = 0;

		while (count > 0 && best > 0.0)
		{
			count--;
			if (listD[count] >= best) continue;
			double x = listX[count];
			double y = listY[count];
			double w = listZ[count];
			int level = listLevel[count];
			int color = listColor[count];

			if (level == leaves)
			{
				// three steps without digits give the box from -1 to 1
				for (int i = 0; i < 3; i++)
				{
					double temp = x;
					x = 2.0 * w;
					double tempY = y;
					y = temp + b * w;
					w = tempY + a * w;
				}
				double dist = max((fabs(x) - 1.0) / rowX[depth], (fabs(y) - 1.0) / rowY[depth]);
				dist = max(dist, (fabs(w) - 1.0) / rowZ[depth]);
				if (dist < best)
				{
					best = dist;
					aux.color = 3.0 + 16.0 * (color & 1) + 2.0 * ((color >> 1) & 1) + ((color >> 2) & 1);
				}
				continue;
			}

			// the two halves
			level++;
			int left = depth - level;
			double nextY = x + b * w;
			double nextZ = y + a * w;
			double nextX = 2.0 * w;
			double distYZ =
				max((fabs(nextY) - sizeY[left]) / rowY[level], (fabs(nextZ) - sizeZ[left]) / rowZ[level]);
			double distNear = max((fabs(fabs(nextX) - 0.5) - sizeX[left]) / rowX[level], distYZ);
			double distFar = max((fabs(nextX) + 0.5 - sizeX[left]) / rowX[level], distYZ);
			int nearHalf = (nextX > 0.0) ? 1 : 0;
			double digit = (nextX > 0.0) ? 0.5 : -0.5;
			double groupSize = 2.0 * sizeX[left] / rowX[level];

			for (int i = 0; i < 2; i++)
			{
				// the nearer half is the last one in the list
				double dist = (i == 0) ? distFar : distNear;
				int part = (i == 0) ? 1 - nearHalf : nearHalf;
				if (dist >= best) continue;
				int newColor = (level <= 3) ? color + (part << (level - 1)) : color;
				if (dist > 0.25 * groupSize)
				{
					best = dist;
					aux.color = 3.0 + 16.0 * (newColor & 1);
					continue;
				}
				listX[count] = (i == 0) ? nextX + digit : nextX - digit;
				listY[count] = nextY;
				listZ[count] = nextZ;
				listD[count] = dist;
				listLevel[count] = level;
				listColor[count] = newColor;
				count++;
			}
		}
	}

	aux.dist = best / aux.DE;

	// a large z ends the iteration, so that the shape is calculated only once
	z = CVector4(1e10, 0.0, 0.0, 0.0);
}
