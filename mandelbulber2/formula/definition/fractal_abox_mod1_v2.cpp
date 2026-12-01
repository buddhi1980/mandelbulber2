
/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2020 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
 * ABoxMod1 (mb3d1), a formula from Mandelbulb3D by DarkBeam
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

	if (aux.i >= fractal->transformCommon.startIterationsA
			&& aux.i < fractal->transformCommon.stopIterationsA)
	{
		// Step 2: Box fold with FoldX/Y/ZMod (additionConstant000)
		// x = Fold - abs(abs(x+FoldXM) - Fold) - abs(FoldXM)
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
		}

		// Track color changes from box fold

		if (z.x != oldZ.x) addCol += fractal->mandelbox.color.factor.x;
		if (z.y != oldZ.y) addCol += fractal->mandelbox.color.factor.y;
		if (fractal->transformCommon.functionEnabled && z.z != oldZ.z)
			addCol += fractal->mandelbox.color.factor.z;
	}

	if (aux.i >= fractal->transformCommon.startIterationsB
			&& aux.i < fractal->transformCommon.stopIterationsB)
	{
		// Step 3: Spherical inversion
		// rr = x^2 + y^2 + z^2
		// if rr < sqr(Min_R) then m = Scale/sqr(Min_R)
		// elif rr < 1 then m = Scale/rr
		// else m = 1

		double rr = z.Dot(z);
		if (rr < fractal->transformCommon.minR0) // (rr < minRSqr)
		{
			z *= fractal->transformCommon.maxMinR0factor;
			aux.DE *= fractal->transformCommon.maxMinR0factor;
			addCol += fractal->mandelbox.color.factorSp1;
		}
		else if (rr < fractal->transformCommon.maxR2d1)
		{
			double tglad_factor2 = fractal->transformCommon.maxR2d1 / rr;
			z *= tglad_factor2;
			aux.DE *= tglad_factor2;
			addCol += fractal->mandelbox.color.factorSp2;
		}
	}
	z *= actualScale;
	aux.DE = aux.DE * fabs(actualScale) + 1.0;

	if (aux.i >= fractal->transformCommon.startIterationsR
			&& aux.i < fractal->transformCommon.stopIterationsR)
				z = fractal->transformCommon.rotationMatrix2.RotateVector(z);



	if (aux.i >= fractal->transformCommon.startIterationsC
			&& aux.i < fractal->transformCommon.stopIterationsC)
	{
		// Step 4: Scale by actualScale
	//	z *= actualScale;
	//	aux.DE = aux.DE * fabs(actualScale) + 1.0;

		// Step 5: Add constant c (with Cx/Cy swap - key ABox feature)
		// x = x * m + Cy  -> z.x += const_c.y
		// y = y * m + Cx  -> z.y += const_c.x
		// z = z * m + Cz  -> z.z += const_c.z
		z.x += aux.const_c.y * fractal->transformCommon.constantMultiplier111.x;
		z.y += aux.const_c.x * fractal->transformCommon.constantMultiplier111.y;
		z.z += aux.const_c.z * fractal->transformCommon.constantMultiplier111.z;
	}

	if (aux.i >= fractal->transformCommon.startIterationsD
			&& aux.i < fractal->transformCommon.stopIterationsD)
	{
		z += fractal->transformCommon.offset000;
	}

	if (fractal->transformCommon.functionEnabledEFalse
			&& aux.i >= fractal->transformCommon.startIterationsE
			&& aux.i < fractal->transformCommon.stopIterationsE)
	{
		z = fabs(z + fractal->transformCommon.offsetF000)
				- fabs(z - fractal->transformCommon.offsetF000) - z;
	}

	// Rotation
	if (fractal->transformCommon.rotationEnabled && aux.i >= fractal->transformCommon.startIterationsR
			&& aux.i < fractal->transformCommon.stopIterationsR)
	{
		z = fractal->transformCommon.rotationMatrix.RotateVector(z);
	}

	// color
	if (fractal->foldColor.auxColorEnabledFalse && aux.i >= fractal->foldColor.startIterationsA
		&& aux.i < fractal->foldColor.stopIterationsA)
	{
	//	double addCol = fabs(z.x * z.y) * fractal->foldColor.difs0;
	//	addCol += fractal->foldColor.difs0000.x * stretch
	//		+ fractal->foldColor.difs0000.y * fabs(z.z)
	//		+ fractal->foldColor.difs0000.w * fabs(oldZ.z - z.z);
	//	if (fractal->foldColor.difs0000.z != 0.0)
	//		addCol += fractal->foldColor.difs0000.z * (oldZ - z).Length();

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
