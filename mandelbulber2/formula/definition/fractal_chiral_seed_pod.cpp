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
 * Chiral Seed Pod - a sphere with 24 buds, and every bud carries 24 smaller ones, up to three times
 * The buds are placed like the vertices of a snub cube, which has a left and a right form. With
 * the handedness 1 the positions are slightly deformed, the regular snub cube needs 1.3126. The
 * handedness of the smaller buds is a second control, so they can turn while the 24 large buds
 * stay in place.
 * Near the shape the distance is exact, far away it is the distance to a bounding sphere, which is
 * never larger. The 24 positions are one point turned by the rotations of a cube. The nearest of
 * them follows from the sorted absolute coordinates, with a correction when a mirror image would
 * be nearer. The buds of a bud are tested only when the bounding sphere around all of them is
 * nearer than the best distance so far. The rule for the coordinates of the 24 positions is on
 * page 562 of the reference.
 * Idea: spheres on spheres after the Sphereflake by Eric Haines (1986), snub cube after H. S. M.
 * Coxeter (1985).
 * Made here: the arrangement with 24 buds, the handedness for each generation, and the distance
 * with a search and simple bounds far away.
 * Related: Sphere Cluster (TGlad).
 * @reference
 * https://www.realtimerendering.com/erich/rtrt/index.html
 * https://doi.org/10.1007/BF01161657
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalChiralSeedPod::cFractalChiralSeedPod() : cAbstractFractal()
{
	nameInComboBox = "Chiral Seed Pod";
	internalName = "chiral_seed_pod";
	internalID = fractal::chiralSeedPod;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalChiralSeedPod::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	const double t = 0.5436890126920764; // solution of t^3 + t^2 + t = 1
	// size of a bud relative to its parent
	double ratio = max(0.001, min(fractal->transformCommon.offset02, 0.999));
	int levels = min(max(fractal->transformCommon.int3, 1), 3); // generations of buds

	// for each generation: position of a bud relative to its parent, its radius, and the radius of
	// the sphere around the bud with everything it carries
	double p1[3];
	double p2[3];
	double p3[3];
	double radius[3];
	double around[3];
	double size = 0.75 * fractal->transformCommon.scaleB1;
	double center = size;
	double shift = 1.0 - ratio;
	double hand = 0.7618575191 * t * t * fractal->transformCommon.scale1;
	for (int k = 0; k < levels; k++)
	{
		double third = max(-t, min(t, hand));
		double len = sqrt(1.0 + t * t + third * third);
		p1[k] = shift / len;
		p2[k] = shift * t / len;
		p3[k] = shift * third / len;
		size *= ratio;
		radius[k] = size;
		shift *= ratio;
		hand *= fractal->transformCommon.scaleA1;
	}
	double bound = radius[levels - 1];
	for (int k = levels - 1; k >= 0; k--)
	{
		around[k] = max(bound, radius[k]);
		shift /= ratio;
		bound = shift + around[k];
	}

	double r = z.Length();
	double dist = r - max(center, bound);
	double color = 0.0;

	if (dist < 0.3) // farther away the distance to the bounding sphere is enough
	{
		dist = r - center;

		// Walk through the tree of buds: x, y and z are relative to the bud whose own buds are tested.
		double x[3];
		double y[3];
		double w[3];
		int next[3];
		x[0] = z.x;
		y[0] = z.y;
		w[0] = z.z;
		next[0] = -1;
		int level = 0;

		while (level >= 0)
		{
			if (next[level] < 0)
			{
				next[level] = 0;

				// Distance to the nearest of the 24 buds: sort the absolute values, mirrored is true when
				// this needs a reflection
				bool mirrored = p3[level] < 0.0;
				if (x[level] < 0.0) mirrored = !mirrored;
				if (y[level] < 0.0) mirrored = !mirrored;
				if (w[level] < 0.0) mirrored = !mirrored;
				double w1 = fabs(x[level]);
				double w2 = fabs(y[level]);
				double w3 = fabs(w[level]);
				double temp;
				if (w2 > w1)
				{
					temp = w1;
					w1 = w2;
					w2 = temp;
					mirrored = !mirrored;
				}
				if (w3 > w2)
				{
					temp = w2;
					w2 = w3;
					w3 = temp;
					mirrored = !mirrored;
				}
				if (w2 > w1)
				{
					temp = w1;
					w1 = w2;
					w2 = temp;
					mirrored = !mirrored;
				}
				double s1 = p1[level];
				double s2 = p2[level];
				double s3 = fabs(p3[level]);

				double d1 = w1 - s1;
				double d2 = w2 - s2;
				double d3 = w3 - s3;
				double dd = d1 * d1 + d2 * d2 + d3 * d3;
				if (mirrored)
				{
					// the cheapest way to change the handedness: swap two values or change one sign
					double change = min((w1 - w2) * (s1 - s2), (w2 - w3) * (s2 - s3));
					dd += 2.0 * min(change, 2.0 * w3 * s3);
				}
				double d = sqrt(dd) - radius[level];
				if (d < dist)
				{
					dist = d;
					color = 4.0 * (level + 1.0);
				}

				if (level == levels - 1) next[level] = 24;
			}

			if (next[level] > 23)
			{
				level--;
			}
			else
			{
				// The permutations 0 to 2 are even, 3 to 5 are odd.
				int perm = next[level] / 4;
				int signs = next[level] - 4 * perm;
				next[level] = next[level] + 1;
				double cx = p1[level];
				double cy = p2[level];
				double cz = p3[level];
				if (perm == 1 || perm == 3) cx = p2[level];
				if (perm == 2 || perm == 5) cx = p3[level];
				if (perm == 2 || perm == 3) cy = p1[level];
				if (perm == 1 || perm == 4) cy = p3[level];
				if (perm == 1 || perm == 5) cz = p1[level];
				if (perm == 2 || perm == 4) cz = p2[level];
				if (perm > 2) cz = -cz;
				if (signs == 1 || signs == 3)
				{
					cx = -cx;
					cz = -cz;
				}
				if (signs > 1)
				{
					cy = -cy;
					cz = -cz;
				}
				cx = x[level] - cx;
				cy = y[level] - cy;
				cz = w[level] - cz;
				double limit = dist + around[level];
				if (limit > 0.0 && cx * cx + cy * cy + cz * cz < limit * limit)
				{
					level++;
					x[level] = cx;
					y[level] = cy;
					w[level] = cz;
					next[level] = -1;
				}
			}
		}
	}

	// a preceding transform can have changed the scale
	dist /= aux.DE;
	if (dist < aux.dist)
	{
		aux.dist = dist;
		aux.color += color;
	}

	// The shape is complete after one iteration, so leave the loop.
	z.x = 1e16;
}
