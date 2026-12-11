
/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2020 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
 * ABoxMod1V2, a formula from Mandelbulb3D by DarkBeam
 * Based on the documented formula from ABoxMod1.m3f:
 *   Scale = Scale + Scale_vary*(abs(Scale)-1)
 *   x = Fold-abs(abs(x+FoldXM)-Fold)-abs(FoldXM)
 *   y = Fold-abs(abs(y+FoldYM)-Fold)-abs(FoldYM)
 *   z = Fold-abs(abs(z+FoldZM)-Fold)-abs(FoldZM)
 *   if rr < sqr(Min_R) then m = Scale/sqr(Min_R) else
 *   if rr < 1 then m = Scale/rr else m = Scale
 *   x = x * m + Cy
 *   y = y * m + Cx
 *   z = z * m + Cz
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalAboxMod1V2::cFractalAboxMod1V2() : cAbstractFractal()
{
	nameInComboBox = "Abox - Mod1 V2";
	internalName = "abox_mod1_v2";
	internalID = fractal::aboxMod1V2;
	DEType = analyticDEType;
	DEFunctionType = linearDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionLinear;
	coloringFunction = coloringFunctionIFS;
}

void cFractalAboxMod1V2::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	double addCol = 0.0;
	// Step 1: Mandelbox scale variation
	// Scale = Scale + Scale_vary*(abs(Scale)-1)
	double actualScale =
		fractal->mandelbox.scale + fractal->mandelboxVary4D.scaleVary * (fabs(aux.actualScale) - 1.0);
	aux.actualScale = actualScale;

	// Step 2: Box fold with FoldX/Y/ZMod (additionConstantA000)
	// x = Fold - abs(abs(x+FoldXM) - Fold) - abs(FoldXM)
	if (aux.i >= fractal->transformCommon.startIterationsA
			&& aux.i < fractal->transformCommon.stopIterationsA)
	{
		CVector4 fold = fractal->transformCommon.additionConstant222;
		double foldXM = fractal->transformCommon.additionConstantA000.x;
		double foldYM = fractal->transformCommon.additionConstantA000.y;
		double foldZM = fractal->transformCommon.additionConstantA000.z;

		CVector4 oldZ = z;
		z.x = fold.x - fabs(fabs(z.x + foldXM) - fold.x) - fabs(foldXM);
		z.y = fold.y - fabs(fabs(z.y + foldYM) - fold.y) - fabs(foldYM);

		if (fractal->transformCommon.functionEnabled)
		{
			z.z = fold.z - fabs(fabs(z.z + foldZM) - fold.z) - fabs(foldZM);
			if (z.z != oldZ.z)
				addCol += fractal->foldColor.difs0000.z;
		}

		// Track color changes from box fold
		if (z.x != oldZ.x) addCol += fractal->foldColor.difs0000.x;
		if (z.y != oldZ.y) addCol += fractal->foldColor.difs0000.y;
	}

	// Step 3: Spherical inversion
	// rr = x^2 + y^2 + z^2
	// if rr < sqr(Min_R) then m = Scale/sqr(Min_R)
	// elif rr < 1 then m = Scale/rr
	// else m = 1
	if (aux.i >= fractal->transformCommon.startIterationsB
			&& aux.i < fractal->transformCommon.stopIterationsB)
	{
		double rr = z.Dot(z);
		if (rr < fractal->transformCommon.minR0) // (rr < minRSqr)
		{
			z *= fractal->transformCommon.maxMinR0factor;
			aux.DE *= fractal->transformCommon.maxMinR0factor;
			addCol += fractal->foldColor.difs0000.w;
		}
		else if (rr < fractal->transformCommon.maxR2d1)
		{
			double tglad_factor2 = fractal->transformCommon.maxR2d1 / rr;
			z *= tglad_factor2;
			aux.DE *= tglad_factor2;
			addCol += fractal->foldColor.difs0;
		}
	}

	// Step 4: Scale by actualScale
	z *= actualScale;
	aux.DE = aux.DE * fabs(actualScale) + 1.0;

	// rotation
	if (aux.i >= fractal->transformCommon.startIterationsR
			&& aux.i < fractal->transformCommon.stopIterationsR)
				z = fractal->transformCommon.rotationMatrix2.RotateVector(z);

	// Step 5: Add constant c (with Cx/Cy swap)
	// x = x * m + Cy  -> z.x += const_c.y
	// y = y * m + Cx  -> z.y += const_c.x
	// z = z * m + Cz  -> z.z += const_c.z
	if (fractal->transformCommon.addCpixelEnabled && aux.i >= fractal->transformCommon.startIterationsC
			&& aux.i < fractal->transformCommon.stopIterationsC)
	{
		CVector4 addCpx = aux.const_c;
		if (fractal->transformCommon.addCpixelEnabledFalse)
			addCpx = CVector4(addCpx.y, addCpx.x, addCpx.z, 0.0f);

		z.x += addCpx.y * fractal->transformCommon.offsetA000.x;
		z.y += addCpx.x * fractal->transformCommon.offsetA000.y;
		z.z += addCpx.z * fractal->transformCommon.offsetA000.z;
	}

	// offset
	if (aux.i >= fractal->transformCommon.startIterationsD
			&& aux.i < fractal->transformCommon.stopIterationsD)
	{
		z += fractal->transformCommon.offset000;
	}

	// tglad boxfold
	if (fractal->transformCommon.functionEnabledEFalse
			&& aux.i >= fractal->transformCommon.startIterationsE
			&& aux.i < fractal->transformCommon.stopIterationsE)
	{
		z = fabs(z + fractal->transformCommon.offsetF000)
				- fabs(z - fractal->transformCommon.offsetF000) - z;

		// color mode 2
		CVector4 invLimit = 1.0 / fractal->transformCommon.offsetF000;
		CVector4 factor = fractal->transformCommon.additionConstantP000;
		addCol += factor.x * min(fabs(z.x) * invLimit.x, 1.0);
		addCol += factor.y * min(fabs(z.y) * invLimit.y, 1.0);
		addCol += factor.z * min(fabs(z.z) * invLimit.z, 1.0);
	}

	// Rotation
	if (fractal->transformCommon.rotationEnabledFalse && aux.i >= fractal->transformCommon.startIterationsT
			&& aux.i < fractal->transformCommon.stopIterationsT)
	{
		z = fractal->transformCommon.rotationMatrix.RotateVector(z);
	}

	// color
	if (fractal->foldColor.auxColorEnabledFalse && aux.i >= fractal->foldColor.startIterationsA
		&& aux.i < fractal->foldColor.stopIterationsA)
	{
		if (!fractal->foldColor.auxColorEnabledBFalse)
		{
			aux.color += addCol;
		}
		else
		{
			if ((fractal->foldColor.int0 + aux.i) % fractal->foldColor.int2 == 0)
				aux.color += addCol;
		}
	}
}
