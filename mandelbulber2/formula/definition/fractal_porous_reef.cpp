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
 * Porous Reef - a ball with large pores, whose walls contain smaller pores
 * Each layer is a sum of 12 waves with random directions and phases (Gaussian random field, like
 * in spinodal metamaterials). The small pores can be stretched in one direction and rotated. A
 * band below the large surfaces always stays solid.
 * The distance is the value of the sum divided by its largest possible slope. For 12 waves with
 * unit directions n the slope is not larger than the maximum of the sum of |n * u| for all unit
 * vectors u, which was calculated for the directions below. Minimum and maximum keep this
 * property.
 * Idea: waves by J. W. Cahn (1965), S. Kumar and others (2020). Solid skin over a filling after A.
 * Pasko and others (2009).
 * Made here: the choice of the waves in both layers, the stretch of the small pores and the
 * distance estimate.
 * @reference
 * https://doi.org/10.1063/1.1695731
 * https://doi.org/10.1038/s41524-020-0341-6
 * https://eprints.bournemouth.ac.uk/9808/1/TR-NCCA-2009-02.pdf
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalPorousReef::cFractalPorousReef() : cAbstractFractal()
{
	nameInComboBox = "Porous Reef";
	internalName = "porous_reef";
	internalID = fractal::porousReef;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionABox;
}

void cFractalPorousReef::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	// random numbers of the first layer: directions x, y, z and phase
	const double ax[12] = {0.013006, 0.222474, -0.869864, 0.012124, -0.829100, -0.610619, 0.038852,
		-0.253034, 0.866081, -0.911043, 0.188850, -0.654291};
	const double ay[12] = {-0.007069, 0.879103, -0.181362, -0.939849, -0.228779, -0.700687, 0.772754,
		-0.934186, 0.304985, 0.186307, -0.500642, -0.053792};
	const double az[12] = {-0.999890, -0.421525, 0.458741, -0.341375, 0.510150, 0.369029, 0.633515,
		-0.251537, 0.396091, 0.367819, 0.844804, -0.754327};
	const double ap[12] = {5.800437, 4.325982, 4.044827, 3.628117, 5.730237, 5.707232, 2.338889,
		2.107294, 5.260100, 2.087598, 0.958646, 1.870125};
	// second layer
	const double bx[12] = {-0.275365, -0.453814, 0.639545, -0.069095, -0.991103, 0.346472, 0.541440,
		-0.536953, 0.839689, 0.505838, -0.205747, -0.854742};
	const double by[12] = {0.950635, -0.171061, -0.617025, 0.464726, -0.054863, 0.924809, 0.194469,
		0.799551, -0.432186, 0.862117, 0.960229, 0.442638};
	const double bz[12] = {-0.143060, 0.874523, 0.458544, -0.882754, 0.121260, -0.157114, 0.817940,
		-0.269073, 0.328842, 0.029710, -0.188757, -0.271087};
	const double bp[12] = {2.089609, 3.340520, 3.858151, 1.465431, 5.695675, 2.876673, 5.422461,
		3.990641, 3.985737, 3.243654, 3.172692, 4.329083};

	double frequency = max(fabs(fractal->transformCommon.scale6), 1e-6);
	double wall = fractal->transformCommon.offsetp05;
	double amplitude = 0.408248; // square root of 2 / 12

	double dist = sqrt(z.x * z.x + z.y * z.y + z.z * z.z) - fractal->transformCommon.scale1p1; // ball

	if (dist < 0.3)
	{
		// large pores
		double sum = 0.0;
		for (int i = 0; i < 12; i++)
		{
			sum += cos(frequency * (ax[i] * z.x + ay[i] * z.y + az[i] * z.z) + ap[i]);
		}
		double large = (sum - fractal->transformCommon.offset0 / amplitude) / (frequency * 7.50615);
		dist = max(dist, large);
		aux.color = 2.0;

		// small pores: only below the solid band
		if (large < -wall)
		{
			CVector4 p = z;
			if (fractal->transformCommon.functionEnabledRFalse)
				p = fractal->transformCommon.rotationMatrix.RotateVector(p);
			double frequency2 = frequency * max(fabs(fractal->transformCommon.scale4), 1e-6);
			double stretch = fabs(fractal->transformCommon.scale05);
			p.x *= stretch;
			sum = 0.0;
			for (int i = 0; i < 12; i++)
			{
				sum += cos(frequency2 * (bx[i] * p.x + by[i] * p.y + bz[i] * p.z) + bp[i]);
			}
			double fine = (sum - fractal->transformCommon.offsetA0 / amplitude)
										/ (frequency2 * max(stretch, 1.0) * 8.48160);
			dist = max(dist, min(-large - wall, fine));
			aux.color = 14.0 - 60.0 * large;
		}
	}

	aux.dist = dist / aux.DE;

	// a large z ends the iteration, so that the shape is calculated only once
	z = CVector4(1e10, 0.0, 0.0, 0.0);
}
