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
 * Hyperbolic Beadwork - spheres on the edges of the hyperbolic tiling {4,5}
 * Five squares meet at every corner. In the Poincare disk the squares and the beads become smaller
 * towards the rim, and the pattern never ends. The disk is the middle plane of a ball which is a
 * model of the hyperbolic space. There every bead is a hyperbolic sphere, all beads of one kind
 * have the same size.
 * The distance is safe: reflections move the point into the triangle between corner, middle of an
 * edge and middle of a square, where the nearest beads are known. This gives the exact hyperbolic
 * distance. Its smallest Euclidean length is the one in the direction to the rim.
 * Idea: the tiling {4,5}, see D. Joyce, and the motif by J. Holden and L. Holden (Bridges 2014).
 * Made here: beads as a relief on a plate, which can be moved, with own sizes for edges, corners
 * and centers.
 * @reference
 * https://mathcs.clarku.edu/~djoyce/poincare/poincare.html
 * https://archive.bridgesmathart.org/2014/bridges2014-405.html
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalHyperbolicBeadwork::cFractalHyperbolicBeadwork() : cAbstractFractal()
{
	nameInComboBox = "Hyperbolic Beadwork";
	internalName = "hyperbolic_beadwork";
	internalID = fractal::hyperbolicBeadwork;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalHyperbolicBeadwork::FormulaCode(
	CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double px = z.x;
	double py = z.y;
	double pz = z.z;
	double col = 0.0;

	// hyperbolic lengths of the triangle with the angles pi / 5 (corner), pi / 4, pi / 2
	const double halfEdge = 0.6268696629; // acosh(cos(pi / 4) / sin(pi / 5))
	const double mirrorX = 1.7989074399;	// centre of the sphere that is the third mirror
	const double mirrorR2 = 2.2360679775; // mirrorX * mirrorX - 1

	int beads = fractal->transformCommon.int6; // beads per edge
	if (beads < 1) beads = 1;
	double step = 2.0 * halfEdge / beads;
	double size = 0.25 * step * fabs(fractal->transformCommon.scale1);

	// tanh of the half radius for the beads on edges, at corners and in the middle of squares
	double tEdge = tanh(size);
	double tCorner = tanh(size * fabs(fractal->transformCommon.scaleA1));
	double tMiddle = tanh(size * fabs(fractal->transformCommon.scale2));

	// all beads are between two spherical caps through the rim of the disk
	double apex = max(max(tEdge, tCorner), max(tMiddle, 0.01));
	double capC = (1.0 - apex * apex) / (2.0 * apex);
	double capR = (1.0 + apex * apex) / (2.0 * apex);
	double rr = px * px + py * py + pz * pz;
	double lens = (rr + 2.0 * capC * fabs(pz) - 1.0)
								/ (sqrt(px * px + py * py + (fabs(pz) + capC) * (fabs(pz) + capC)) + capR);
	double dist = lens;

	if (lens < 0.1 && rr < 0.999999)
	{
		double inside = 1.0 - rr;
		double r = sqrt(rr);

		// movement of the pattern in the hyperbolic plane
		double bx = fractal->transformCommon.offset000.x;
		double by = fractal->transformCommon.offset000.y;
		double bb = bx * bx + by * by;
		if (bb > 0.9025)
		{
			double shrink = 0.95 / sqrt(bb);
			bx *= shrink;
			by *= shrink;
			bb = 0.9025;
		}
		double bp = 2.0 * (bx * px + by * py);
		double den = 1.0 / (1.0 + bp + bb * rr);
		double fb = 1.0 + bp + rr;
		px = (fb * bx + (1.0 - bb) * px) * den;
		py = (fb * by + (1.0 - bb) * py) * den;
		pz = (1.0 - bb) * pz * den;
		double w = (1.0 - bb) * inside * den; // 1 - |p|^2, kept apart because of its precision

		// reflections into the triangle
		int n;
		bool ready = false;
		for (n = 0; n < 48; n++)
		{
			py = fabs(py);
			for (int k = 0; k < 2; k++)
			{
				double side = 0.8090169944 * py - 0.5877852523 * px; // line at the angle pi / 5
				if (side > 0.0)
				{
					px += 1.1755705046 * side;
					py = fabs(py - 1.6180339888 * side);
				}
			}
			double mx = px - mirrorX;
			double m2 = mx * mx + py * py + pz * pz;
			if (m2 >= mirrorR2)
			{
				ready = true;
				break;
			}
			double scale = mirrorR2 / m2;
			px = mirrorX + mx * scale;
			py *= scale;
			pz *= scale;
			w *= scale;
		}

		double nearest = 0.0; // tanh of the half hyperbolic distance
		if (ready)
		{
			// bead at the corner, u is tanh of the half distance to its centre
			double d2 = px * px + py * py + pz * pz;
			double u = sqrt(d2);
			nearest = (u - tCorner) / (1.0 - u * tCorner);
			col = 1.0;

			// nearest bead on the edge
			double q = 2.0 * px / (1.0 + d2);
			if (q > 0.999) q = 0.999;
			int k = (int)(floor(0.5 * log((1.0 + q) / (1.0 - q)) / step + 0.5));
			if (k > beads / 2) k = beads / 2;
			if (k < 1) k = 1;
			if (beads > 1)
			{
				double c = tanh(0.5 * step * k);
				d2 = (px - c) * (px - c) + py * py + pz * pz;
				u = sqrt(d2 / (d2 + w * (1.0 - c * c)));
				u = (u - tEdge) / (1.0 - u * tEdge);
				if (u < nearest)
				{
					nearest = u;
					col = 3.0 + 4.0 * k / beads;
				}
			}

			// bead in the middle of the square
			if (tMiddle > 0.0)
			{
				double cx = px - 0.3219688836;
				double cy = py - 0.2339240866;
				d2 = cx * cx + cy * cy + pz * pz;
				u = sqrt(d2 / (d2 + w * 0.8416155597));
				u = (u - tMiddle) / (1.0 - u * tMiddle);
				if (u < nearest)
				{
					nearest = u;
					col = 7.0;
				}
			}
		}
		double beadDist = inside * nearest / (1.0 + r * nearest);
		if (beadDist > dist) dist = beadDist;
	}

	// round plate under the beads
	if (fractal->transformCommon.functionEnabled)
	{
		double thickness = 0.5 * fractal->transformCommon.offsetp05;
		double dr = sqrt(z.x * z.x + z.y * z.y) - 1.04;
		double dz = fabs(z.z + thickness) - thickness;
		double plate = min(max(dr, dz), 0.0);
		dr = max(dr, 0.0);
		dz = max(dz, 0.0);
		plate += sqrt(dr * dr + dz * dz);
		if (plate < dist)
		{
			dist = plate;
			col = 9.0;
		}
	}

	aux.dist = min(aux.dist, dist / aux.DE);
	aux.color = col;

	// one evaluation is enough: the point is moved behind the bailout radius
	z.x = 1000.0;
	z.y = 0.0;
	z.z = 0.0;
}
