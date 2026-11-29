/**
 * Mandelbulber v2, a 3D fractal generator  _%}}i*<.         ______
 * Copyright (C) 2020 Mandelbulber Team   _>]|=||i=i<,      / ____/ __    __
 *                                        \><||i|=>>%)     / /   __/ /___/ /_
 * This file is part of Mandelbulber.     )<=i=]=|=i<>    / /__ /_  __/_  __/
 * The project is licensed under GPLv3,   -<>>=|><|||`    \____/ /_/   /_/
 * see also COPYING file in this folder.    ~+{i%+++
 *
 * EiffieCar
 */

#include "all_fractal_definitions.h"
#include "src/fractal.h"

cFractalEiffieCar::cFractalEiffieCar() : cAbstractFractal()
{
	nameInComboBox = "Eiffie Car";
	internalName = "eiffie_car";
	internalID = fractal::eiffieCar;
	DEType = analyticDEType;
	DEFunctionType = customDEFunction;
	cpixelAddition = cpixelDisabledByDefault;
	defaultBailout = 100.0;
	DEAnalyticFunction = analyticFunctionCustomDE;
	coloringFunction = coloringFunctionDefault;
}

void cFractalEiffieCar::FormulaCode(CVector4 &z, const sFractal *fractal, sExtendedAux &aux)
{
	(void)z;

	CVector4 p0 = aux.const_c;
	CVector4 p = p0;

	p.z = p0.z + 1.5;

	double r = sqrt(p.z * p.z + p.x * p.x);

	CVector4 tp = p0;
	tp.y = max(fabs(p.y) - 0.5, 0.0);
	tp.z = max(r - 2.0, 0.0);
	tp.x = max(-p.z + 1.5, 0.0);
	double d = tp.Length() - 0.1;
	d = max(d, p.x - fractal->transformCommon.scale1p1);				// boot

	p.z = p0.z;
	p.x = p0.x + 0.25;
	p.y = fabs(fabs(p.y) - 0.6);
	p.x = fabs(p.x) - 1.0;
	r = sqrt(p.z * p.z + p.x * p.x);
	tp.x = max(r - 0.25, 0.0);
	tp.y = max(p.y - 0.06, 0.0);
	tp.z = max(-p.z - 0.08, 0.0);

	// IQ's smooth minium function.
	d = -log(exp(-8.0 * d)
					 + exp(-8.0 * (tp.Length() - 0.04)))
			/ 8.0;

	d = max(d, -max(p.y - 0.165, r - 0.24));
	double zcd = 0.0;

	CVector4 q = fabs(p0) - (CVector4){1.0, 0.0, 0.1, 0.0};
	CVector4 zc = q;

	zc.x = max(zc.x, 0.0);
	zc.y -= 0.52;
	zc.y = max(zc.y, 0.0);
	zc.z = max(zc.z, 0.0);
	zcd = zc.Length();
	d = min(zcd, d);

	// wheels
	zc = p;
	double cylR =
		sqrt(zc.x * zc.x + zc.z * zc.z) - 0.2;
	cylR = max(fabs(cylR) - 0.05, cylR);
	double cylH = fabs(zc.y) - 0.1;

	cylR = max(cylR, 0.0);
	cylH = max(cylH, 0.0);
	double cylD = sqrt(cylR * cylR + cylH * cylH);
	cylD = min(max(cylR, cylH), 0.0) + cylD;

	double d2 = cylD - 0.02;

	d = min(d, d2);
	aux.dist = d;

	// aux->color
	if (fractal->foldColor.auxColorEnabledFalse)
	{
		if (aux.dist == d2)
			aux.color = 3.0 + fractal->foldColor.difs0000.y;
		else
			aux.color = 5.0 + fractal->foldColor.difs0000.x;

		if (aux.dist == zcd) aux.color = 4.0 + fractal->foldColor.difs0000.z;
	}
}
