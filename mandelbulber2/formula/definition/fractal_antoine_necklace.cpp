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
 * Antoine Necklace - a ring is replaced by a chain of linked rings, each of these rings by a chain
 * of smaller linked rings, and so on. The links lean alternately by 45 degrees to both sides, so
 * neighbours are at right angles. With an odd number of links the angle is slightly different, so
 * that the chain also closes. The default values keep a gap between all rings.
 * The distance is safe because it is the smallest distance to the rings of the last level, and a
 * chain is only left out if the torus or the sphere around it is farther away than a ring which
 * was already found. Chains far away are replaced by the torus around them, which is always
 * nearer.
 * Idea: L. Antoine, Sur l'homeomorphie de deux figures et de leurs voisinages (1921).
 * Made here: the search and the distance.
 * @reference
 * https://www.numdam.org/item/JMPA_1921_8_4__221_0/
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalAntoineNecklace::cFractalAntoineNecklace() : cAbstractFractal()
{
	nameInComboBox = "Antoine Necklace";
	internalName = "antoine_necklace";
	internalID = fractal::antoineNecklace;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalAntoineNecklace::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	int links = max(fractal->transformCommon.int16, 3);
	int last = min(max(fractal->transformCommon.int3, 1), 6) - 1; // index of the last level
	double stepAngle = 2.0 * M_PI / links;
	double linkSize = sin(0.5 * stepAngle) * fractal->transformCommon.scale015;
	int turn = (links + 1) / 2; // about 90 degrees from link to link, in units of pi / links

	// radius of the tube around everything in a ring, for a ring with the radius 1
	double tube[6];
	tube[last] = fractal->transformCommon.offset02;
	for (int n = last; n > 0; n--)
	{
		tube[n - 1] = linkSize * (1.0 + tube[n]);
	}

	// one entry for each level of the chain which is searched
	double px[6];
	double py[6];
	double pz[6];
	double rho[6];	 // distance from the axis of the ring
	double delta[6]; // angle from the nearest link
	double size[6];	 // radius of the ring
	int nearest[6];	 // index of the nearest link
	int visit[6];		 // number of links which were already checked

	px[0] = z.x;
	py[0] = z.y;
	pz[0] = z.z;
	size[0] = 1.0;
	visit[0] = 0;

	double rootDistance = sqrt(z.x * z.x + z.y * z.y) - 1.0;
	rootDistance = sqrt(rootDistance * rootDistance + z.z * z.z) - tube[0];
	double dist = 1.0e10;
	double color = 1.0;
	int topLink = 0; // link of the largest ring to which the searched rings belong
	int level = 0;
	if (last == 0 || rootDistance > 0.3)
	{
		dist = rootDistance;
		level = -1;
	}

	for (int count = 0; count < 5000 && level >= 0; count++)
	{
		if (visit[level] == 0)
		{
			rho[level] = sqrt(px[level] * px[level] + py[level] * py[level]);
			double angle = 0.0;
			if (rho[level] > 0.0) angle = atan2(py[level], px[level]);
			double index = floor(angle / stepAngle + 0.5);
			nearest[level] = (int)index;
			delta[level] = angle - index * stepAngle;
		}

		// links in the order of the distance: the nearest one, then alternately on both sides
		int side = (visit[level] + 1) / 2;
		if ((visit[level] % 2 == 1) != (delta[level] >= 0.0)) side = -side;
		visit[level]++;

		// position in relation to the center of the link
		double angle = delta[level] - side * stepAngle;
		double radial = rho[level] * cos(angle) - 1.0;
		double tangent = rho[level] * sin(angle);
		double vertical = pz[level];
		double linkDistance = sqrt(radial * radial + tangent * tangent + vertical * vertical);
		int next = level + 1;
		if (visit[level] > links
				|| size[level] * (linkDistance - linkSize * (1.0 + tube[next])) >= dist)
		{
			level--; // the other links are even farther away
			continue;
		}

		// coordinates in the plane of the link
		int link = (nearest[level] + side + 2 * links) % links;
		double turnAngle = 0.5 * stepAngle * ((link * turn) % links);
		if (links % 2 == 0) turnAngle += 0.25 * M_PI;
		double cosTurn = cos(turnAngle);
		double sinTurn = sin(turnAngle);
		double x = tangent / linkSize;
		double y = (radial * cosTurn + vertical * sinTurn) / linkSize;
		double h = (vertical * cosTurn - radial * sinTurn) / linkSize;
		double ring = sqrt(x * x + y * y) - 1.0;
		double newSize = size[level] * linkSize;
		double ringDistance = (sqrt(ring * ring + h * h) - tube[next]) * newSize;
		if (ringDistance >= dist) continue;
		if (level == 0) topLink = link;

		if (next == last || ringDistance > 0.3 * newSize)
		{
			dist = ringDistance;
			color = 1.0 + 4.0 * (link % 2) + (topLink % 2);
		}
		else
		{
			level = next;
			px[level] = x;
			py[level] = y;
			pz[level] = h;
			size[level] = newSize;
			visit[level] = 0;
		}
	}

	aux.dist = dist / aux.DE;
	aux.color = color;
	z.x = 1000.0; // the shape is complete after one iteration
}
