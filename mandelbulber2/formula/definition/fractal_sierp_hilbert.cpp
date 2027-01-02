/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2020 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
* sierpHilbert by DarkBeam
* @reference
* http://www.fractalforums.com/mandelbulb-3d/custom-formulas-and-transforms-release-t17106/
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalSierpHilbert::cFractalSierpHilbert() : cAbstractFractal()
{
	nameInComboBox = "SierpHilbert";
	internalName = "sierp_hilbert";
	internalID = fractal::sierpHilbert;
	DEType = analyticDEType;
	DEFunctionType = linearDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 10.0;
	DEAnalyticFunction = analyticFunctionLinear;
	coloringFunction = coloringFunctionIFS;
}

void cFractalSierpHilbert::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	// Apply Rotation1 (m0)
CVector4 rot1 = fractal->transformCommon.rotationMatrixXYZ.RotateVector(z);

	double t1 = rot1.z;
	double t2 = rot1.y;
	double t3 = -rot1.x;

	// Sorting network & conditional folds
	double t5 = min(t2, t3);
	double t10 = -max(t2, t3);
	double t7 = min(t1, t5);
	double t9 = max(t1, t5);
	double t12 = min(t9, t10);
	double t14 = max(t9, t10);

	double edge2 = fractal->transformCommon.offset1; // default 1.0
	double edge1 = fractal->transformCommon.offset2; // default 2.0

	double t8 = (edge2 <= 0.0) ? -t7 : edge2 - fabs(edge2 + t7);
	double t13 = (edge1 <= 0.0) ? -t12 : edge1 - fabs(edge1 + t12);

	// Reconstruct vector and apply Rotation2 (m1)
	CVector4 v(t8, t13, t14, 0.0);
v = fractal->transformCommon.rotationMatrix2XYZ.RotateVector(v);

	// Scale and offset
	double scale = fractal->transformCommon.scale3; // default 3.0
	CVector4 cScale = fractal->transformCommon.constantMultiplier111; // default (1, 1, 1)

	z = v * scale - (scale - 1.0) * cScale;
//	z.w = 0.0;

	// Analytic DE update (linear scale factor)
	aux.DE = aux.DE * fabs(scale) * fractal->analyticDE.scale1 + fractal->analyticDE.offset1;
//	aux.dist = z.Length() / aux.DE;

}
