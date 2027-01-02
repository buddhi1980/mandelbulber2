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
 * Coil of Coils - a ring is wound into a coil, the wire of this coil is wound again, and the wire
 * of the second coil is wound once more. All turns of the second coil are checked in the order of
 * their angle around the ring, until the others are farther away than the wire which was already
 * found. The nearest point of a turn is found with Newton steps, and near the wire also the
 * nearest point of the third coil. The steps may end at a place which is not the nearest one, so
 * the distance is multiplied by 0.84. With this factor it was compared with brute force at random
 * points for many sets of parameters. This is a test and not a proof.
 * Idea: N. H. Fletcher, T. Tarnopolskaya and F. R. de Hoog, Wave propagation on helices and
 * hyperhelices (2001), and V.-L. Saw and L. Y. Chew, Helicalised fractals (2013).
 * Made here: separate controls for each coil, and the search.
 * @reference
 * https://doi.org/10.1098/rspa.2000.0654
 * https://arxiv.org/abs/1306.4502
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalCoilOfCoils::cFractalCoilOfCoils() : cAbstractFractal()
{
	nameInComboBox = "Coil of Coils";
	internalName = "coil_of_coils";
	internalID = fractal::coilOfCoils;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalCoilOfCoils::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double turns1 = max(fractal->transformCommon.int8X, 2);
	double turns2 = turns1 * max(fractal->transformCommon.int8Y, 2); // around the whole ring
	double radius1 = fractal->transformCommon.scale025;
	double radius2 = fractal->transformCommon.offset01;
	int turns3 = fractal->transformCommon.int8Z; // for one turn of the second coil, 0 = simple wire
	double radius3 = (turns3 > 0) ? fabs(fractal->transformCommon.offsetp05) : 0.0;
	double wire = fractal->transformCommon.offsetp01;
	double tube = wire + radius3; // radius around the center line of the second coil

	double slope = radius1 * turns1;
	double stepAngle = 2.0 * M_PI / turns2; // angle around the ring for one turn of the second coil
	// radius of a sphere around one turn of the second coil
	double turnSize =
		fabs(radius2)
		+ 0.5 * stepAngle * sqrt((1.0 + fabs(radius1)) * (1.0 + fabs(radius1)) + slope * slope);

	double rho = sqrt(z.x * z.x + z.y * z.y);
	double theta = 0.0;
	if (rho > 0.0) theta = atan2(z.y, z.x);
	double dist = sqrt((rho - 1.0) * (rho - 1.0) + z.z * z.z) - fabs(radius1) - fabs(radius2) - tube;
	double color = 1.0;
	if (dist < 0.2)
	{
		dist = 1.0e10;
		double nearest = floor(theta / stepAngle + 0.5);
		double delta = theta - nearest * stepAngle;
		for (int n = 0; n < turns2; n++)
		{
			// turns in the order of the angle: the nearest one, then alternately on both sides
			double side = floor(0.5 * n + 0.5);
			if ((n % 2 == 1) != (delta >= 0.0)) side = -side;
			double angle = delta - side * stepAngle; // angle between the turn and the point
			double cosAngle = cos(angle);
			double sinAngle = sin(angle);
			double away = cosAngle > 0.0 ? rho * fabs(sinAngle) : rho;
			if (away - turnSize - tube >= dist) break; // the other turns are even farther away

			// position in the frame of the wire of the first coil
			double turn = (nearest + side) / turns2;
			double a = turns1 * turn;
			a = 2.0 * M_PI * (a - floor(a));
			double ca = cos(a);
			double sa = sin(a);
			double q = 1.0 + radius1 * ca;
			double pr = rho * cosAngle - q;
			double pt = rho * sinAngle;
			double pz = z.z - radius1 * sa;
			double gap = sqrt(pr * pr + pt * pt + pz * pz) - turnSize - tube;
			if (gap >= dist) continue;
			if (gap > 0.5 * turnSize)
			{
				dist = gap; // far away, the sphere around the turn is enough
				continue;
			}
			double u = pr * ca + pz * sa;
			double speed2 = q * q + slope * slope;
			double w = pz * ca - pr * sa;
			double v = (pt * slope - w * q) / sqrt(speed2);

			// Start: the angle b around the second coil which points to the point, or the nearest place
			// along the wire of the first coil. The first one is better near the coil, the second one
			// near the wire of the first coil.
			double b = 0.0;
			if (u != 0.0 || v != 0.0) b = atan2(v, u);
			double along = turns2 * (pt * q + w * slope) / speed2;
			double stretch = speed2 / (turns2 * turns2);
			double best = 1.0e10;
			double first = b;
			for (int k = 0; k < 5; k++)
			{
				double test = first + (along - first) * 0.25 * k;
				double value = stretch * (test - along) * (test - along)
											 - 2.0 * radius2 * (u * cos(test) + v * sin(test));
				if (value < best)
				{
					best = value;
					b = test;
				}
			}

			// Newton steps to the nearest point of this turn, then to the nearest point of the third coil
			double length2 = 1.0e10;
			double change = 0.0;
			double newDist = 1.0e10;
			double secondStart = 0.0;
			double found = 1.0e10; // of the first start
			double foundPlace = 0.0;
			for (int step = 0; step < 18; step++)
			{
				double s = b / turns2;
				ca = cos(a + turns1 * s);
				sa = sin(a + turns1 * s);
				double cb = radius2 * cos(b);
				double sb = radius2 * sin(b);
				q = 1.0 + radius1 * ca;
				double speed = sqrt(q * q + slope * slope);
				double c = q / speed;
				double d = slope / speed;
				// direction from the first coil in the directions radius, tangent and height of the ring
				double ex = cb * ca + sb * c * sa;
				double ey = sb * d;
				double eh = cb * sa - sb * c * ca;
				double dx = rho * cos(angle - s) - q - ex;
				double dy = rho * sin(angle - s) - ey;
				double dz = z.z - radius1 * sa - eh;

				// derivative of the second coil along the ring
				double dq = -slope * sa;
				double dSpeed = c * dq;
				double dc = (dq - c * dSpeed) / speed;
				double dd = -d * dSpeed / speed;
				double kx = dq - turns2 * sb * ca - turns1 * cb * sa + turns2 * cb * c * sa + sb * dc * sa
										+ sb * c * turns1 * ca - ey;
				double ky = turns2 * cb * d + sb * dd + q + ex;
				double kz = slope * ca - turns2 * sb * sa + turns1 * cb * ca - turns2 * cb * c * ca
										- sb * dc * ca + sb * c * turns1 * sa;
				double k2 = kx * kx + ky * ky + kz * kz;
				double newLength2 = dx * dx + dy * dy + dz * dz;

				if (step < 5)
				{
					if (newLength2 > length2)
					{
						// the step was too long
						b -= 0.7 * change;
						change *= 0.3;
						continue;
					}
					length2 = newLength2;
					// the main part of the second derivative points to the first coil
					double curvature = k2 + turns2 * turns2 * (dx * ex + dy * ey + dz * eh);
					change = turns2 * (dx * kx + dy * ky + dz * kz) / max(curvature, 0.1 * k2);
					change = min(max(change, -1.5), 1.5);
					b += change;
					continue;
				}
				if (step == 5)
				{
					newDist = sqrt(min(length2, newLength2)) - tube;
					// without the third coil or far away the tube around it is enough
					if (turns3 == 0 || newDist > 2.0 * radius3 || newDist >= dist) break;
				}

				// position in the frame of the wire of the second coil: along, outward and across
				double k = sqrt(k2);
				double tx = kx / k;
				double ty = ky / k;
				double th = kz / k;
				double t = dx * tx + dy * ty + dz * th;
				double dot = ex * tx + ey * ty + eh * th;
				double ux = ex - dot * tx;
				double uy = ey - dot * ty;
				double uh = eh - dot * th;
				double lengthU = sqrt(ux * ux + uy * uy + uh * uh) + 1.0e-20;
				ux /= lengthU;
				uy /= lengthU;
				uh /= lengthU;
				u = dx * ux + dy * uy + dz * uh;
				v = dx * (ty * uh - th * uy) + dy * (th * ux - tx * uh) + dz * (tx * uy - ty * ux);
				k /= turns2 * turns3; // way along the wire for the angle 1 of the third coil
				double phase = turns3 * b;

				if (step == 5)
				{
					// start with the two lowest places of the third coil, seen as a straight one
					along = phase + t / k;
					best = 1.0e10;
					double second = 1.0e10;
					double value1 = 1.0e10;
					double value2 = 1.0e10;
					for (int n3 = 0; n3 < 20; n3++)
					{
						double test = (n3 - 9.5) * 0.4487989505128276;
						double value =
							k * k * test * test - 2.0 * radius3 * (u * cos(along + test) + v * sin(along + test));
						if (value1 <= value2 && value1 < value)
						{
							double place = (along + test - 0.4487989505128276) / turns3;
							if (value1 < best)
							{
								second = best;
								secondStart = b;
								best = value1;
								b = place;
							}
							else if (value1 < second)
							{
								second = value1;
								secondStart = place;
							}
						}
						value2 = value1;
						value1 = value;
					}
					if (second > 1.0e9) secondStart = b;
					length2 = 1.0e10;
					change = 0.0;
					continue;
				}

				if (step == 11)
				{
					found = length2;
					foundPlace = b;
					b = secondStart;
					length2 = 1.0e10;
					change = 0.0;
					continue;
				}

				double cp = radius3 * cos(phase);
				double sp = radius3 * sin(phase);
				newLength2 = t * t + (u - cp) * (u - cp) + (v - sp) * (v - sp);
				if (newLength2 > length2)
				{
					b -= 0.7 * change;
					change *= 0.3;
					continue;
				}
				length2 = newLength2;
				newDist = sqrt(min(length2, found)) - wire;
				// derivative along the wire, with the rotation of the frame around the first coil
				double wx = -slope * sa / speed;
				double wh = slope * ca / speed;
				double rate = 1.0 + (wx * tx + c * ty + wh * th) / turns3;
				double bend = wx * (ty * uh - th * uy) + c * (th * ux - tx * uh) + wh * (tx * uy - ty * ux);
				k -= cp * bend / turns3;
				double inward = k * k + rate * rate * (u * cp + v * sp);
				double kk = k * k + rate * rate * radius3 * radius3;
				change = (t * k + rate * (v * cp - u * sp)) / max(inward, 0.1 * kk);
				change = min(max(change, -1.0), 1.0) / turns3;
				b += change;
			}
			if (newDist < dist)
			{
				if (found < length2) b = foundPlace;
				dist = newDist;
				color = 3.0 + 2.0 * cos(a + turns1 * b / turns2);
			}
		}
		dist *= 0.84;
	}

	aux.dist = dist / aux.DE;
	aux.color = color;
	z.x = 1000.0; // the shape is complete after one iteration
}
