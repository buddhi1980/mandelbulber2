/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
 *                                        ,=mm=§M ]=4 yJKA"/-Nsaj  "Bw,==,,
 * This file is part of Mandelbulber.    §R.r= jw",M  Km .mM  FW ",§=ß., ,TN
 *                                     ,4R =%["w[N=7]J '"5=],""]]M,w,-; T=]M
 * Mandelbulber is free software:     §R.ß~-Q/M=,=5"v"]=Qf,'§"M= =,M.§ Rz]M"Kw
 * you can redistribute it and/or     §w "xDY.J ' -"m=====WeC=\ ""%""y=%"]"" §
 * modify it under the terms of the    "§M=M =D=4"N #"%==A%p M§ M6  R' #"=~.4M
 * GNU General Public License as        §W =, ][T"]C  §  § '§ e===~ U  !§[Z ]N
 * published by the                    4M",,Jm=,"=e~  §  §  j]]""N  BmM"py=ßM
 * Free Software Foundation,          ]§ T,M=& 'YmMMpM9MMM%=w=,,=MT]M m§;'§,
 * either version 3 of the License,    TWw [.j"5=~N[=§%=%W,T ]R,"=="Y[LFT ]N
 * or (at your option)                   TW=,-#"%=;[  =Q:["V""  ],,M.m == ]N
 * any later version.                      J§"mr"] ,=,," =="""J]= M"M"]==ß"
 *                                          §= "=C=4 §"eM "=B:m|4"]#F,§~
 * Mandelbulber is distributed in            "9w=,,]w em%wJ '"~" ,=,,ß"
 * the hope that it will be useful,                 . "K=  ,=RMMMßM"""
 * but WITHOUT ANY WARRANTY;                            .'''
 * without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with Mandelbulber. If not, see <http://www.gnu.org/licenses/>.
 *
 * ###########################################################################
 *
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * Tests of the new formulas of 2.36: known values of the formulas and safe distances
 */

#include "test.hpp"

#include <cmath>
#include <complex>
#include <memory>
#include <vector>

#include "fractal.h"
#include "fractparams.hpp"
#include "initparameters.hpp"
#include "parameters.hpp"
#include "random.hpp"

#include "formula/definition/all_fractal_definitions.h"

namespace
{
CVector4 iterate(
	cAbstractFractal &formula, const sFractal &fractal, CVector4 z, CVector4 c, sExtendedAux *aux)
{
	const bool isBulb = formula.getCpixelAddition() == fractal::cpixelEnabledByDefault;
	if (!isBulb)
	{
		// one step with the start values of the program gives the distance
		*aux = {};
		aux->DE = 1.0;
		aux->dist = 1000.0;
		aux->color = 1.0;
	}
	aux->const_c = isBulb ? c : z;
	aux->c = c;
	formula.FormulaCode(z, &fractal, *aux);
	// the program adds the constant after the formula
	if (isBulb) z += c;
	return z;
}

void checkPlatonicBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	// tetrahedron
	{
		par->Set("combo5", 0);
		const sFractal fractal(par);
		cFractalPlatonicBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(0.001867800, -0.555633146, -0.185117041, 0.0)).Length() < 2e-9);
		const int expected[4] = {0, 12, 4, 10}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// cube
	{
		par->Set("combo5", 1);
		const sFractal fractal(par);
		cFractalPlatonicBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(0.058711968, 0.315405398, 0.370367844, 0.0)).Length() < 2e-9);
		const int expected[4] = {0, 4, 3, 4}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// octahedron
	{
		par->Set("combo5", 2);
		const sFractal fractal(par);
		cFractalPlatonicBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.229462824, -0.202967723, -0.272435159, 0.0)).Length() < 2e-9);
		const int expected[4] = {0, 0, 4, 5}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// dodecahedron
	{
		par->Set("combo5", 3);
		const sFractal fractal(par);
		cFractalPlatonicBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.112195564, 0.231906297, -0.126435458, 0.0)).Length() < 2e-9);
		const int expected[4] = {5, 5, 5, 4}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// icosahedron
	{
		par->Set("combo5", 4);
		const sFractal fractal(par);
		cFractalPlatonicBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.144990525, 0.391549781, 0.561842074, 0.0)).Length() < 2e-9);
		const int expected[4] = {9, 0, 5, 7}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// the derivative is not smaller than the real one, and nothing breaks at the center and the poles
	{
		const sFractal fractal(par);
		cFractalPlatonicBulb formula;
		const CVector4 zero(0.0, 0.0, 0.0, 0.0);
		sExtendedAux aux = {};
		for (const CVector4 &point : points)
		{
			aux.DE = 1.0;
			iterate(formula, fractal, point, zero, &aux);
			const double derivative = aux.DE - 1.0;
			for (int axis = 0; axis < 3; axis++)
			{
				CVector4 d(axis == 0 ? 1e-6 : 0.0, axis == 1 ? 1e-6 : 0.0, axis == 2 ? 1e-6 : 0.0, 0.0);
				const CVector4 difference = iterate(formula, fractal, point + d, zero, &aux)
																		- iterate(formula, fractal, point - d, zero, &aux);
				QVERIFY(difference.Length() / 2e-6 < derivative + 1e-5);
			}
		}
		for (const CVector4 &point :
			{zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0)})
		{
			aux.DE = 1.0;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkMorphBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	// a = 3.07, b = 3.94
	{
		par->Set("transf_scale_3", 3.07);
		par->Set("transf_scale_4", 3.94);
		const sFractal fractal(par);
		cFractalMorphBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(0.356575172, -0.147887129, 0.138034575, 0.0)).Length() < 2e-9);
		const int expected[4] = {5, 32, 3, 9}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// a = 0, b = 0: w^5
	{
		par->Set("transf_scale_3", 0.0);
		par->Set("transf_scale_4", 0.0);
		const sFractal fractal(par);
		cFractalMorphBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.017726386, 0.019125837, 0.409133203, 0.0)).Length() < 2e-9);
		const int expected[4] = {0, 26, 4, 0}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// a = -5, b = 0: the octahedron
	{
		par->Set("transf_scale_3", -5.0);
		par->Set("transf_scale_4", 0.0);
		const sFractal fractal(par);
		cFractalMorphBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.229462824, -0.202967723, -0.272435159, 0.0)).Length() < 2e-9);
		const int expected[4] = {0, 0, 4, 5}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// the derivative is not smaller than the real one, and nothing breaks at the center and the poles
	{
		const sFractal fractal(par);
		cFractalMorphBulb formula;
		const CVector4 zero(0.0, 0.0, 0.0, 0.0);
		sExtendedAux aux = {};
		for (const CVector4 &point : points)
		{
			aux.DE = 1.0;
			iterate(formula, fractal, point, zero, &aux);
			const double derivative = aux.DE - 1.0;
			for (int axis = 0; axis < 3; axis++)
			{
				CVector4 d(axis == 0 ? 1e-6 : 0.0, axis == 1 ? 1e-6 : 0.0, axis == 2 ? 1e-6 : 0.0, 0.0);
				const CVector4 difference = iterate(formula, fractal, point + d, zero, &aux)
																		- iterate(formula, fractal, point - d, zero, &aux);
				QVERIFY(difference.Length() / 2e-6 < derivative + 1e-5);
			}
		}
		for (const CVector4 &point :
			{zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0)})
		{
			aux.DE = 1.0;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkLattesBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	// power 3
	{
		const sFractal fractal(par);
		cFractalLattesBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(0.564178024, -0.065725028, -0.142770367, 0.0)).Length() < 2e-9);
		const int expected[4] = {4, 0, 5, 4}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// the derivative is not smaller than the real one, and nothing breaks at the center and the poles
	{
		const sFractal fractal(par);
		cFractalLattesBulb formula;
		const CVector4 zero(0.0, 0.0, 0.0, 0.0);
		sExtendedAux aux = {};
		for (const CVector4 &point : points)
		{
			aux.DE = 1.0;
			iterate(formula, fractal, point, zero, &aux);
			const double derivative = aux.DE - 1.0;
			for (int axis = 0; axis < 3; axis++)
			{
				CVector4 d(axis == 0 ? 1e-6 : 0.0, axis == 1 ? 1e-6 : 0.0, axis == 2 ? 1e-6 : 0.0, 0.0);
				const CVector4 difference = iterate(formula, fractal, point + d, zero, &aux)
																		- iterate(formula, fractal, point - d, zero, &aux);
				QVERIFY(difference.Length() / 2e-6 < derivative + 1e-5);
			}
		}
		for (const CVector4 &point :
			{zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0)})
		{
			aux.DE = 1.0;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkMcmullenBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	// n = 2, lambda = -0.2
	{
		par->Set("transf_int_2", 2);
		par->Set("transf_offset_02", -0.2);
		const sFractal fractal(par);
		cFractalMcmullenBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(0.136563214, 0.186763995, 0.431937147, 0.0)).Length() < 2e-9);
		const int expected[4] = {5, 0, 3, 3}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// the derivative is not smaller than the real one, and nothing breaks at the center and the poles
	{
		const sFractal fractal(par);
		cFractalMcmullenBulb formula;
		const CVector4 zero(0.0, 0.0, 0.0, 0.0);
		sExtendedAux aux = {};
		for (const CVector4 &point : points)
		{
			aux.DE = 1.0;
			iterate(formula, fractal, point, zero, &aux);
			const double derivative = aux.DE - 1.0;
			for (int axis = 0; axis < 3; axis++)
			{
				CVector4 d(axis == 0 ? 1e-6 : 0.0, axis == 1 ? 1e-6 : 0.0, axis == 2 ? 1e-6 : 0.0, 0.0);
				const CVector4 difference = iterate(formula, fractal, point + d, zero, &aux)
																		- iterate(formula, fractal, point - d, zero, &aux);
				QVERIFY(difference.Length() / 2e-6 < derivative + 1e-5);
			}
		}
		for (const CVector4 &point :
			{zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0)})
		{
			aux.DE = 1.0;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkBlaschkeBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	// n = 4, q = 0.4
	{
		par->Set("transf_int_3", 4);
		par->Set("transf_scale_08", 0.4);
		const sFractal fractal(par);
		cFractalBlaschkeBulb formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.042332217, 0.059256983, 0.484558142, 0.0)).Length() < 2e-9);
		const int expected[4] = {0, 12, 5, 0}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// the derivative is not smaller than the real one, and nothing breaks at the center and the poles
	{
		const sFractal fractal(par);
		cFractalBlaschkeBulb formula;
		const CVector4 zero(0.0, 0.0, 0.0, 0.0);
		sExtendedAux aux = {};
		for (const CVector4 &point : points)
		{
			aux.DE = 1.0;
			iterate(formula, fractal, point, zero, &aux);
			const double derivative = aux.DE - 1.0;
			for (int axis = 0; axis < 3; axis++)
			{
				CVector4 d(axis == 0 ? 1e-6 : 0.0, axis == 1 ? 1e-6 : 0.0, axis == 2 ? 1e-6 : 0.0, 0.0);
				const CVector4 difference = iterate(formula, fractal, point + d, zero, &aux)
																		- iterate(formula, fractal, point - d, zero, &aux);
				QVERIFY(difference.Length() / 2e-6 < derivative + 1e-5);
			}
		}
		for (const CVector4 &point :
			{zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0)})
		{
			aux.DE = 1.0;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkCyclicQuadratic(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	// one step and the number of steps
	{
		const sFractal fractal(par);
		cFractalCyclicQuadratic formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 h = iterate(formula, fractal, points[0], CVector4(0.0, 0.0, 0.0, 0.0), &aux);
		QVERIFY((h - CVector4(-0.24, 0.45, -0.05, 0.0)).Length() < 2e-9);
		const int expected[4] = {5, 23, 6, 4}; // 0: stays bounded
		for (int i = 0; i < 4; i++)
		{
			CVector4 z(0.0, 0.0, 0.0, 0.0);
			int escaped = 0;
			aux.DE = 1.0;
			for (int n = 1; n <= 500 && escaped == 0; n++)
			{
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// (0, -0.5, -0.5) stays bounded
	{
		const sFractal fractal(par);
		cFractalCyclicQuadratic formula;
		sExtendedAux aux = {};
		aux.DE = 1.0;
		const CVector4 c(0.0, -0.5, -0.5, 0.0);
		CVector4 z(0.0, 0.0, 0.0, 0.0);
		for (int n = 0; n < 500; n++)
		{
			z = iterate(formula, fractal, z, c, &aux);
			QVERIFY(z.Length() < 10.0);
		}
	}
	// the derivative is not smaller than the real one, and nothing breaks at the center and the poles
	{
		const sFractal fractal(par);
		cFractalCyclicQuadratic formula;
		const CVector4 zero(0.0, 0.0, 0.0, 0.0);
		sExtendedAux aux = {};
		for (const CVector4 &point : points)
		{
			aux.DE = 1.0;
			iterate(formula, fractal, point, zero, &aux);
			const double derivative = aux.DE - 1.0;
			for (int axis = 0; axis < 3; axis++)
			{
				CVector4 d(axis == 0 ? 1e-6 : 0.0, axis == 1 ? 1e-6 : 0.0, axis == 2 ? 1e-6 : 0.0, 0.0);
				const CVector4 difference = iterate(formula, fractal, point + d, zero, &aux)
																		- iterate(formula, fractal, point - d, zero, &aux);
				QVERIFY(difference.Length() / 2e-6 < derivative + 1e-5);
			}
		}
		for (const CVector4 &point :
			{zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0)})
		{
			aux.DE = 1.0;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkChiralSeedPod(const std::shared_ptr<cParameterContainer> &par)
{
	// the distance on a line through a large bud, for the same handedness of the small buds, none and
	// the opposite one; analytic value of the 601 spheres
	cFractalChiralSeedPod formula;
	par->Set("transf_int_3", 2);
	const double t = 0.5436890126920764;
	const double third = 0.7618575191 * t * t;
	const CVector3 seed = CVector3(1.0, t, third) * (1.0 / CVector3(1.0, t, third).Length());
	const double expected[3] = {0.0, 0.0153451349, 0.04};
	for (int i = 0; i < 3; i++)
	{
		par->Set("transf_scaleA_1", 1.0 - i);
		const sFractal fractal(par);
		sExtendedAux aux;
		iterate(formula, fractal, CVector4(seed * 0.99, 0.0), CVector4(), &aux);
		QVERIFY(fabs(aux.dist - expected[i]) < 1e-9);
	}
	par->Set("transf_scaleA_1", 1.0);

	// all spheres of two and three generations (601 and 14425), the last one with the other
	// handedness
	auto rotated = [](int n, const CVector3 &p)
	{
		// even permutations with an even number of signs, odd permutations with an odd number
		const double v[3] = {p.x, p.y, p.z};
		const int k = n / 4;
		const bool odd = k > 2;
		const double sx = n % 2 ? -1.0 : 1.0;
		const double sy = n % 4 > 1 ? -1.0 : 1.0;
		const double sz = sx * sy * (odd ? -1.0 : 1.0);
		if (odd) return CVector3(sx * v[(k + 1) % 3], sy * v[k % 3], sz * v[(k + 2) % 3]);
		return CVector3(sx * v[k], sy * v[(k + 1) % 3], sz * v[(k + 2) % 3]);
	};
	for (int levels = 2; levels <= 3; levels++)
	{
		const double hand = levels == 2 ? 1.0 : -1.0;
		par->Set("transf_int_3", levels);
		par->Set("transf_scaleA_1", hand);
		const sFractal fractal(par);
		const CVector3 seed2(seed.x, seed.y, seed.z * hand);
		const int points = levels == 2 ? 200 : 60;
		for (int n = 0; n < points; n++)
		{
			const double height = 1.0 - 2.0 * (n + 0.5) / points;
			const double ring = sqrt(1.0 - height * height);
			const CVector3 point =
				CVector3(ring * cos(2.4 * n), ring * sin(2.4 * n), height) * (0.8 + 0.4 * (n % 7) / 7.0);
			double distance = point.Length() - 0.75;
			for (int i = 0; i < 24; i++)
			{
				const CVector3 q1 = point - rotated(i, seed) * 0.8;
				distance = qMin(distance, q1.Length() - 0.15);
				for (int j = 0; j < 24; j++)
				{
					const CVector3 q2 = q1 - rotated(j, seed2) * 0.16;
					distance = qMin(distance, q2.Length() - 0.03);
					for (int k = 0; k < 24 && levels == 3; k++)
						distance = qMin(distance, (q2 - rotated(k, seed) * 0.032).Length() - 0.006);
				}
			}
			sExtendedAux aux;
			iterate(formula, fractal, CVector4(point, 0.0), CVector4(), &aux);
			if (distance > 0.0)
				QVERIFY(fabs(aux.dist - distance) < 1e-9);
			else
				QVERIFY(aux.dist < 1e-9);
		}
	}
}

void checkQuasicrystalChambers(const std::shared_ptr<cParameterContainer> &par)
{
	// The sum of the waves at the centre is 1 for the phase 0 and 0.00910615 for the phase pi, so the
	// centre is solid only when the threshold is below these values
	cFractalQuasicrystalChambers formula;
	auto distance = [&](double phase, double threshold, const CVector3 &point)
	{
		par->Set("transf_offset_0", phase);
		par->Set("transf_offset_p1", threshold);
		const sFractal fractal(par);
		sExtendedAux aux;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(), &aux);
		return aux.dist;
	};
	const CVector3 centre(0.0, 0.0, 0.0);
	QVERIFY(distance(0.0, 1.0 - 1e-9, centre) <= 0.0);
	QVERIFY(distance(0.0, 1.0 + 1e-9, centre) > 0.0);
	QVERIFY(distance(M_PI, 0.00910615 - 1e-8, centre) <= 0.0);
	QVERIFY(distance(M_PI, 0.00910615 + 1e-8, centre) > 0.0);

	// the distance at every point is never larger than the one to a solid point
	const CVector3 solid[2] = {CVector3(0.05, 0.02, 0.03), CVector3(-0.02, 0.06, 0.01)};
	for (const CVector3 &target : solid)
	{
		QVERIFY(distance(0.0, 0.25, target) <= 0.0);
		for (int n = 0; n < 200; n++)
		{
			const double height = 1.0 - 2.0 * (n + 0.5) / 200.0;
			const double ring = sqrt(1.0 - height * height);
			const CVector3 point =
				target + CVector3(ring * cos(2.4 * n), ring * sin(2.4 * n), height) * (0.01 * n);
			QVERIFY(distance(0.0, 0.25, point) <= (point - target).Length() + 1e-9);
		}
	}
}

void checkChebyshevChambers(const std::shared_ptr<cParameterContainer> &par)
{
	// degree 4, y = z = 1/sqrt(2): with the aperture -0.08 there is a gap around x = 0 with the half
	// width sin(acos(1 - 0.08) / 4)= 0.100509, with 0.08 the gap is closed
	cFractalChebyshevChambers formula;
	auto distance = [&](double degree, double aperture, const CVector3 &point)
	{
		par->Set("transf_scale_8", degree);
		par->Set("transf_offset_p05", aperture);
		const sFractal fractal(par);
		sExtendedAux aux;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(), &aux);
		return aux.dist;
	};
	const double s = sqrt(0.5);
	const double width = sin(acos(1.0 - 0.08) / 4.0);
	QVERIFY(fabs(width - 0.100509) < 1e-6);
	QVERIFY(distance(4.0, -0.08, CVector3(width - 1e-9, s, s)) > 0.0);
	QVERIFY(distance(4.0, -0.08, CVector3(width + 1e-9, s, s)) <= 0.0);
	QVERIFY(distance(4.0, 0.08, CVector3(0.0, s, s)) <= 0.0);

	// never larger than the distance to a solid point, also from outside of the cube
	const CVector3 target(width + 1e-9, s, s);
	for (int n = 0; n < 400; n++)
	{
		const double height = 1.0 - 2.0 * (n + 0.5) / 400.0;
		const double ring = sqrt(1.0 - height * height);
		const CVector3 point =
			target + CVector3(ring * cos(2.4 * n), ring * sin(2.4 * n), height) * (0.005 * n);
		QVERIFY(distance(4.0, -0.08, point) <= (point - target).Length() + 1e-9);
	}

	// no cut at x = 1: with y = z = sin(45 degrees) the other two are at their minimum -1, so the
	// solid ends where cosh(4 * acosh(x)) = 1 + 0.08
	const double end = cosh(acosh(1.08) / 4.0);
	QVERIFY(distance(4.0, 0.08, CVector3(end - 1e-9, s, s)) <= 0.0);
	const double gap = distance(4.0, 0.08, CVector3(end + 1e-6, s, s));
	QVERIFY(gap > 0.9e-6 && gap <= 1e-6);
}

void checkCapsuleRelief(const std::shared_ptr<cParameterContainer> &par)
{
	// radius of the shape in one direction for 1, 2 and 3 levels, with the grain angle 90 degrees and
	// on the smooth side
	cFractalCapsuleRelief formula;
	CVector3 direction(0.382683432365, 0.853553390593, 0.353553390593);
	direction /= direction.Length();
	auto distance = [&](int levels, double angle, const CVector3 &point)
	{
		par->Set("transf_int_3", levels);
		par->Set("transf_angle_0", angle);
		const sFractal fractal(par);
		sExtendedAux aux;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(), &aux);
		return aux.dist;
	};
	auto radiusIs = [&](int levels, double angle, const CVector3 &dir, double radius)
	{
		// the gap along the radius is divided by the factor of the safe distance, which is below 1.48
		return distance(levels, angle, dir * (radius - 2e-9)) <= 0.0
					 && distance(levels, angle, dir * (radius + 2e-9)) > 0.0
					 && distance(levels, angle, dir * (radius + 0.01)) <= 0.01
					 && distance(levels, angle, dir * (radius + 0.01)) > 0.01 / 1.48;
	};
	QVERIFY(radiusIs(1, 0.0, direction, 1.068631758));
	QVERIFY(radiusIs(2, 0.0, direction, 1.117958896));
	QVERIFY(radiusIs(3, 0.0, direction, 1.128741333));
	QVERIFY(radiusIs(3, 90.0, direction, 1.117958896));
	QVERIFY(radiusIs(3, 0.0, CVector3(direction.x, -direction.y, direction.z), 1.068631758));
}

void checkRomanesco(const std::shared_ptr<cParameterContainer> &par)
{
	// points on the axis and close to the first buds
	{
		cFractalRomanesco formula;
		par->Set("transf_int_3", 0);
		sFractal fractal(par);
		auto distance = [&](CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		// a single cone: the base is at z = -0.57, the tip at z = 0.8
		QVERIFY(fabs(distance(CVector4(0.0, 0.0, -0.67, 0.0)) - 0.1) < 1e-9);
		QVERIFY(fabs(distance(CVector4(0.0, 0.0, 0.8, 0.0))) < 1e-9);
		// a cone with one bud: the position of a point in the bud gives the distance times the size
		par->Set("transf_int_3", 1);
		par->Set("transf_scaleA_1", 2.0 / 70.0);
		fractal = sFractal(par);
		const double t = sqrt(0.5);
		const double angle = 2.0 * M_PI * 0.381966011250105;
		const double size = 0.055 + 0.23 * t;
		const double height = 1.25 + 0.05; // above the tip of the bud
		const double radial = 0.7544 * t + size * height * sin(0.98);
		const double z = 1.15 * (1.0 - t) + size * height * cos(0.98) - 0.45;
		const double expected = size * 0.05 * 0.98 / sqrt(1.25 * 1.25 + 0.98 * 0.98);
		QVERIFY(
			fabs(distance(CVector4(radial * cos(angle), radial * sin(angle), z, 0.0)) - expected) < 1e-9);
		par->Set("transf_int_3", 3);
		par->Set("transf_scaleA_1", 1.0);
		// far away the distance is smaller than the real one, but not useless
		fractal = sFractal(par);
		const double far = distance(CVector4(0.0, 0.0, 5.0, 0.0));
		QVERIFY(far < 5.0 - 0.8 && far > 3.5);
	}
}

void checkAntoineNecklace(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the nearest ring, compared with rings whose position is known
	{
		cFractalAntoineNecklace formula;
		par->Set("transf_int_16", 16);
		par->Set("transf_int_3", 1);
		par->Set("transf_scale_015", 0.6); // small links which don't reach their neighbours
		sFractal fractal(par);
		auto distance = [&](CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		// one ring: radius 1, thickness 0.2
		QVERIFY(fabs(distance(CVector4(0.0, 0.0, 0.0, 0.0)) - 0.8) < 1e-9);
		QVERIFY(fabs(distance(CVector4(1.0, 0.0, 0.5, 0.0)) - 0.3) < 1e-9);
		// a chain: the first link has its center at (1, 0, 0) and leans by 45 degrees
		par->Set("transf_int_3", 2);
		fractal = sFractal(par);
		const double size = sin(M_PI / 16.0) * 0.6;
		QVERIFY(fabs(distance(CVector4(1.0, 0.0, 0.0, 0.0)) - 0.8 * size) < 1e-9);
		QVERIFY(fabs(distance(CVector4(1.0, size, 0.0, 0.0)) + 0.2 * size) < 1e-9);
		const double lean = size * sqrt(0.5);
		QVERIFY(fabs(distance(CVector4(1.0 + lean, 0.0, lean, 0.0)) + 0.2 * size) < 1e-9);
		// chain of chains: first link of the first link
		par->Set("transf_int_3", 3);
		fractal = sFractal(par);
		QVERIFY(fabs(distance(CVector4(1.0, size, 0.0, 0.0)) - 0.8 * size * size) < 1e-9);
		par->Set("transf_scale_015", 1.5);
	}
}

void checkSpherePacking(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the nearest sphere, compared with spheres whose position is known
	{
		cFractalSpherePacking formula;
		par->Set("transf_offset_p01", 0.01);
		par->Set("transf_int8_X", 8);
		sFractal fractal(par);
		auto distance = [&](CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		const double r = sqrt(6.0) - 2.0; // radius of the four large spheres
		const double axis = sqrt(1.0 / 3.0);
		// outside: distance from the sphere around everything
		QVERIFY(fabs(distance(CVector4(2.0, 0.0, 0.0, 0.0)) - 1.0) < 1e-9);
		// a large sphere touches the outer sphere at (1, 1, 1) / sqrt(3)
		QVERIFY(fabs(distance(CVector4(axis, axis, axis, 0.0))) < 1e-9);
		const double center = (1.0 - r) * axis;
		QVERIFY(fabs(distance(CVector4(center, center, center, 0.0)) + r) < 1e-9);
		// the sphere in the middle touches the four large ones
		QVERIFY(fabs(distance(CVector4(0.0, 0.0, 0.0, 0.0)) + 1.0 - 2.0 * r) < 1e-9);
		// first sphere on the opposite side: mirror image of the first large one
		const double bend = 3.0 / r - 1.0 - 1.0 / r;
		const double shift = -2.0 * (1.0 / r - 1.0) * axis / bend;
		QVERIFY(fabs(distance(CVector4(shift, shift, shift, 0.0)) + 1.0 / bend) < 1e-9);
		// without depth only the large spheres are left
		par->Set("transf_int8_X", 0);
		fractal = sFractal(par);
		QVERIFY(fabs(distance(CVector4(0.0, 0.0, 0.0, 0.0)) - 1.0 + 2.0 * r) < 1e-9);
		par->Set("transf_int8_X", 8);
	}
}

void checkHornedSphere(const std::shared_ptr<cParameterContainer> &par)
{
	// points on the thick ring, on the first two horns and far away
	{
		cFractalHornedSphere formula;
		par->Set("transf_int_6", 6);
		par->Set("transf_scale_1", 1.0);
		par->Set("transf_offset_05", 0.5);
		sFractal fractal(par);
		auto distance = [&](CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		// lowest point of the ring: there the radius of the horn is 0.34
		QVERIFY(fabs(distance(CVector4(0.0, 0.0, -1.0, 0.0)) + 0.34) < 1e-9);
		// centers of the stems of the first two horns, radius 0.17 * 0.62
		const double height = sqrt(1.0 - 0.62 * 0.62);
		QVERIFY(distance(CVector4(0.62, 0.0, height, 0.0)) < -0.17 * 0.62 + 1e-9);
		QVERIFY(distance(CVector4(-0.62, 0.0, height, 0.0)) < -0.17 * 0.62 + 1e-9);
		// same shape on both sides of the plane y = 0 and between the horns
		QVERIFY(fabs(distance(CVector4(0.3, 0.7, 0.9, 0.0)) - distance(CVector4(0.3, -0.7, 0.9, 0.0)))
						< 1e-9);
		QVERIFY(distance(CVector4(0.0, 0.0, 0.0, 0.0)) > 0.3);
		// never larger than the real distance, which is at most 3 - 1 - 0.34 here
		const double below = distance(CVector4(0.0, 0.0, -3.0, 0.0));
		QVERIFY(below > 1.6 && below < 1.66 + 1e-9);
	}
}

void checkCoilOfCoils(const std::shared_ptr<cParameterContainer> &par)
{
	// points on the coil, on the wire of the first coil and far away
	{
		cFractalCoilOfCoils formula;
		par->Set("transf_int8_X", 9);
		par->Set("transf_int8_Y", 10);
		par->Set("transf_scale_025", 0.34);
		par->Set("transf_offset_01", 0.105);
		par->Set("transf_int8_Z", 12);
		par->Set("transf_offset_p05", 0.04);
		par->Set("transf_offset_p01", 0.01);
		sFractal fractal(par);
		auto distance = [&](CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		const double factor = 0.84; // part of the formula
		// at the angle 0 the coil is at the distance 1 + 0.34 + 0.105 + 0.04 from the axis
		QVERIFY(fabs(distance(CVector4(1.485, 0.0, 0.0, 0.0)) + 0.01 * factor) < 1e-9);
		QVERIFY(fabs(distance(CVector4(1.505, 0.0, 0.0, 0.0)) - 0.01 * factor) < 1e-9);
		// after one turn of the first coil
		const double angle = 2.0 * M_PI / 9.0;
		QVERIFY(
			fabs(distance(CVector4(1.485 * cos(angle), 1.485 * sin(angle), 0.0, 0.0)) + 0.01 * factor)
			< 1e-9);
		// far away: distance from the torus around everything
		QVERIFY(fabs(distance(CVector4(4.0, 0.0, 0.0, 0.0)) - 2.505) < 1e-9);
		for (const char *name : {"transf_int8_X", "transf_int8_Y", "transf_int8_Z"})
			par->Set(name, 8);
		par->Set("transf_scale_025", 0.25);
		par->Set("transf_offset_01", 0.1);
		par->Set("transf_offset_p05", 0.05);
		par->Set("transf_offset_p01", 0.01);
	}
}

void checkLayeredCube(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the boxes, compared with a list of all 81 boxes of two levels
	cFractalLayeredCube formula;
	par->Set("transf_scale_3", 2.0);
	par->Set("transf_int_A", 0);
	par->Set("transf_int_B", 1);
	const sFractal fractal(par);
	auto distance = [&](const CVector3 &point)
	{
		sExtendedAux aux = {};
		aux.DE = 1.0;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(point, 0.0), &aux);
		return aux.dist;
	};
	std::vector<CVector3> centers;
	for (int i = 0; i < 729; i++)
	{
		const int x1 = i % 3, y1 = i / 3 % 3, z1 = i / 9 % 3;
		const int x2 = i / 27 % 3, y2 = i / 81 % 3, z2 = i / 243;
		if ((x1 + y1 + z1) % 3 != 0 || (x2 + y2 + z2) % 3 != 1) continue;
		centers.push_back(CVector3(3 * x1 + x2 - 4, 3 * y1 + y2 - 4, 3 * z1 + z2 - 4) * (2.0 / 9.0));
	}
	QCOMPARE(int(centers.size()), 81);
	for (int i = 0; i < 1000; i++)
	{
		const CVector3 point(i % 10 * 0.31 - 1.4, i / 10 % 10 * 0.29 - 1.3, i / 100 * 0.3 - 1.35);
		double nearest = 1e20;
		for (const CVector3 &center : centers)
		{
			const CVector3 d(max(fabs(point.x - center.x) - 1.0 / 9.0, 0.0),
				max(fabs(point.y - center.y) - 1.0 / 9.0, 0.0),
				max(fabs(point.z - center.z) - 1.0 / 9.0, 0.0));
			nearest = min(nearest, d.Length());
		}
		const double result = distance(point);
		QVERIFY(result <= nearest + 1e-9);
		// far from a box the distance to a larger box is used
		QVERIFY(result > 0.7 * nearest - 1e-9);
		if (nearest < 0.4) QVERIFY(fabs(result - nearest) < 1e-9);
	}
	// every column of small cubes along z contains exactly one box
	for (int column = 0; column < 81; column++)
	{
		int boxes = 0;
		for (int k = 0; k < 9; k++)
		{
			const CVector3 center(column % 9 - 4, column / 9 - 4, k - 4);
			if (distance(center * (2.0 / 9.0)) == 0.0) boxes++;
		}
		QCOMPARE(boxes, 1);
	}
}

void checkTwindragonSolid(const std::shared_ptr<cParameterContainer> &par)
{
	// a = b = 0 gives a cube with the edge 1
	cFractalTwindragonSolid formula;
	par->Set("transf_int8_X", 8);
	auto distance = [&](double a, double b, const CVector3 &point)
	{
		par->Set("transf_scale_neg1", a);
		par->Set("transf_scale_1", b);
		const sFractal fractal(par);
		sExtendedAux aux = {};
		aux.DE = 1.0;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(point, 0.0), &aux);
		return aux.dist;
	};
	QVERIFY(fabs(distance(0.0, 0.0, CVector3(0.6, 0.1, -0.2)) - 0.1) < 1e-9);
	QVERIFY(fabs(distance(0.0, 0.0, CVector3(0.1, -0.7, 0.3)) - 0.2) < 1e-9);
	QVERIFY(fabs(distance(0.0, 0.0, CVector3(0.0, 0.0, 1.5)) - 1.0) < 1e-9);
	QVERIFY(distance(0.0, 0.0, CVector3(0.49, 0.49, -0.49)) <= 0.0);

	// images of points of the unit cube under all 256 combinations of the two maps are inside, and
	// the distance from other points is never larger than the distance to them
	for (int variant = 0; variant < 2; variant++)
	{
		const double a = (variant == 0) ? -1.0 : 1.0;
		const double b = -a;
		std::vector<CVector3> inside;
		for (int digits = 0; digits < 256; digits++)
		{
			for (int i = 0; i < 8; i++)
			{
				CVector3 p((i & 1) - 0.5, (i >> 1 & 1) - 0.5, (i >> 2) - 0.5);
				p *= 0.999999;
				for (int j = 0; j < 8; j++)
				{
					const double t = (p.x + (digits >> j & 1) - 0.5) / 2.0;
					p = CVector3(p.y - b * t, p.z - a * t, t);
				}
				QVERIFY(distance(a, b, p) <= 0.0);
				inside.push_back(p);
			}
		}
		for (int i = 0; i < 125; i++)
		{
			const CVector3 point(i % 5 * 0.6 - 1.25, i / 5 % 5 * 0.6 - 1.15, i / 25 * 0.6 - 1.2);
			double nearest = 1e20;
			for (const CVector3 &p : inside)
			{
				nearest = min(nearest, (p - point).Length());
			}
			QVERIFY(distance(a, b, point) <= nearest);
		}
	}
	// the same with 24 steps, the depth of the example, and pseudo random digits
	par->Set("transf_int8_X", 24);
	for (int digits = 1; digits < 2000; digits++)
	{
		const int bits = int((digits * 48271LL) % 16777213LL);
		CVector3 p((digits & 1) - 0.5, (digits >> 1 & 1) - 0.5, (digits >> 2 & 1) - 0.5);
		p *= 0.999;
		for (int j = 0; j < 24; j++)
		{
			const double t = (p.x + (bits >> j & 1) - 0.5) / 2.0;
			p = CVector3(p.y - t, p.z + t, t);
		}
		QVERIFY(distance(-1.0, 1.0, p) <= 0.0);
	}
}

void checkHilbertFilament(const std::shared_ptr<cParameterContainer> &par)
{
	// follow the curve: the colors give the order of the grid points
	cFractalHilbertFilament formula;
	par->Set("transf_offset_02", 0.0);
	par->Set("transf_offsetA_05", 0.0);
	for (int order = 1; order <= 4; order++)
	{
		par->Set("transf_int_3", order);
		const sFractal fractal(par);
		const int side = 1 << order;
		const int points = side * side * side;
		const double step = 2.0 / (side - 1);
		auto calculate = [&](const CVector3 &grid, double *color)
		{
			const CVector4 point(grid * step - CVector3(1.0, 1.0, 1.0), 0.0);
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, point, point, &aux);
			*color = aux.color / 25.6;
			return aux.dist / step;
		};
		std::vector<CVector3> path(points, CVector3(-1.0, -1.0, -1.0));
		double color;
		for (int i = 0; i < points; i++)
		{
			const CVector3 grid(i % side, i / side % side, i / side / side);
			QVERIFY(fabs(calculate(grid, &color)) < 1e-9);
			const double index = color * points - 0.5;
			QVERIFY(fabs(index - round(index)) < 1e-6);
			path[int(round(index))] = grid;
		}
		for (int i = 0; i < points; i++)
		{
			// each point has a number of its own, and the next one is a neighbor, also at the end
			QVERIFY(path[i].x >= 0.0);
			const CVector3 next = path[(i + 1) % points];
			QVERIFY(fabs((next - path[i]).Length() - 1.0) < 1e-9);
			QVERIFY(fabs(calculate((path[i] + next) * 0.5, &color)) < 1e-9);
		}
	}
	// a tube with the radius 0.2 and rounded turns: the corner is (sqrt(2) - 1) / 2 away from the
	// turn
	par->Set("transf_int_3", 1);
	par->Set("transf_offset_02", 0.2);
	par->Set("transf_offsetA_05", 0.5);
	const sFractal fractal(par);
	sExtendedAux aux = {};
	aux.DE = 1.0;
	const CVector4 corner(-1.0, -1.0, -1.0, 0.0);
	iterate(formula, fractal, corner, corner, &aux);
	QVERIFY(fabs(aux.dist - 2.0 * ((sqrt(2.0) - 1.0) * 0.5 - 0.2)) < 1e-9);
}

void checkPorousReef(const std::shared_ptr<cParameterContainer> &par)
{
	// with a bias the ball is full, and the distance is the one to the ball
	cFractalPorousReef formula;
	auto distance = [&](const sFractal &fractal, const CVector3 &point)
	{
		sExtendedAux aux = {};
		aux.DE = 1.0;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(point, 0.0), &aux);
		return aux.dist;
	};
	par->Set("transf_scale_1p1", 1.2);
	par->Set("transf_offset_0", 10.0);
	par->Set("transf_offsetA_0", 10.0);
	const sFractal full(par);
	QVERIFY(fabs(distance(full, CVector3(0.0, 1.5, 0.0)) - 0.3) < 1e-9);
	QVERIFY(fabs(distance(full, CVector3(0.0, 0.0, 1.3)) - 0.1) < 1e-9);
	QVERIFY(distance(full, CVector3(0.3, 0.4, 0.5)) < 0.0);

	// the distance never changes faster than the position
	par->Set("transf_offset_0", 0.0);
	par->Set("transf_offsetA_0", 0.0);
	const sFractal fractal(par);
	cRandom random;
	random.Initialize(1);
	int solid = 0;
	for (int i = 0; i < 20000; i++)
	{
		const CVector3 point(random.Random(-0.8, 0.8, 1e-6), random.Random(-0.8, 0.8, 1e-6),
			random.Random(-0.8, 0.8, 1e-6));
		const double step = (i % 2 == 0) ? 0.05 : 0.001;
		const CVector3 other = point
													 + CVector3(random.Random(-step, step, 1e-6),
														 random.Random(-step, step, 1e-6), random.Random(-step, step, 1e-6));
		const double d1 = max(distance(fractal, point), 0.0);
		const double d2 = max(distance(fractal, other), 0.0);
		QVERIFY(fabs(d1 - d2) <= (point - other).Length() + 1e-9);
		if (d1 == 0.0) solid++;
	}
	QVERIFY(solid > 2000 && solid < 18000);

	// Rotating the small pores changes neither the large pores nor the solid band. With a very thick
	// band there are only large pores, and the value is negative below their surface.
	const double band = 0.05;
	par->Set("transf_offset_p05", 100.0);
	const sFractal largePores(par);
	par->Set("transf_offset_p05", band);
	par->Set("transf_rotation", CVector3(40.0, 20.0, 70.0));
	par->Set("transf_function_enabledR_false", true);
	const sFractal rotated(par);
	int inBand = 0, changed = 0;
	for (int i = 0; i < 8000; i++)
	{
		const CVector3 point(i % 20 * 0.07 - 0.66, i / 20 % 20 * 0.07 - 0.67, i / 400 * 0.07 - 0.65);
		const double large = distance(largePores, point);
		const double d1 = distance(fractal, point);
		const double d2 = distance(rotated, point);
		if (large > 0.0)
		{
			QVERIFY(fabs(d1 - large) < 1e-9 && fabs(d2 - large) < 1e-9);
		}
		else if (large > -band)
		{
			QVERIFY(d1 <= 0.0 && d2 <= 0.0);
			inBand++;
		}
		else if ((d1 > 0.0) != (d2 > 0.0))
		{
			changed++;
		}
	}
	QVERIFY(inBand > 100);
	QVERIFY(changed > 0);
}

void checkBorromeanGalleries(const std::shared_ptr<cParameterContainer> &par)
{
	// distances to rings whose position is known
	cFractalBorromeanGalleries formula;
	par->Set("transf_offset_05", 0.5);
	par->Set("transf_offset_01", 0.08);
	par->Set("transf_scale_3", 3.0);
	auto distance = [&](double levels, const CVector3 &point)
	{
		par->Set("transf_scale_4", levels);
		const sFractal fractal(par);
		sExtendedAux aux = {};
		aux.DE = 1.0;
		iterate(formula, fractal, CVector4(point, 0.0), CVector4(point, 0.0), &aux);
		return aux.dist;
	};
	QVERIFY(fabs(distance(1.0, CVector3(0.0, 0.0, 0.0)) - 0.92) < 1e-9);
	// the center lines of two rings are at y = 1 and y = 1.5, so there is a gap of 0.34 between them
	QVERIFY(fabs(distance(1.0, CVector3(0.0, 1.25, 0.0)) - 0.17) < 1e-9);
	QVERIFY(fabs(distance(1.0, CVector3(0.3, 1.0, 0.1)) - 0.02) < 1e-9);
	QVERIFY(fabs(distance(1.0, CVector3(0.0, 0.0, 3.0)) - 1.42) < 1e-9);
	// the second level is smaller by the factor 3, and its tubes grow with the fraction
	QVERIFY(fabs(distance(2.0, CVector3(0.0, 0.0, 0.0)) - 0.92 / 3.0) < 1e-9);
	QVERIFY(fabs(distance(1.5, CVector3(0.0, 0.0, 0.0)) - 0.96 / 3.0) < 1e-9);
	QVERIFY(fabs(distance(6.0, CVector3(0.0, 0.0, 0.0)) - 0.92 / 243.0) < 1e-9);
}

void checkWedgeCrystal(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the prisms
	{
		cFractalWedgeCrystal formula;
		auto distance = [&](const sFractal &fractal, double x, double y, double z)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.dist = 1000.0;
			const CVector4 point(x - 0.35, y - 0.6, z - 0.5, 0.0);
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		for (int depth = 0; depth <= 4; depth++)
		{
			// without gaps the pieces fill the whole prism
			par->Set("transf_int_3", depth);
			par->Set("transf_offset_p05", 0.0);
			const sFractal full(par);
			for (int i = 0; i < 200; i++)
			{
				const double x = 0.5 + 0.5 * sin(1.1 * i);
				const double y = (1.0 - x) * sqrt(3.0) * (0.5 + 0.5 * sin(1.7 * i + 1.0));
				const double z = 0.5 + 0.5 * sin(2.3 * i + 2.0);
				QVERIFY(distance(full, x, y, z) < 1e-9);
			}
			QVERIFY(fabs(distance(full, -0.1, 0.1, 0.3) - 0.1) < 1e-9);
			QVERIFY(fabs(distance(full, 0.2, 0.3, 1.15) - 0.15) < 1e-9);
		}
		// one step with gaps: 0.05 around the whole prism, 0.025 around the eight pieces
		par->Set("transf_int_3", 1);
		par->Set("transf_offset_p05", 0.05);
		const sFractal gaps(par);
		QVERIFY(fabs(distance(gaps, 0.4, 0.5, 0.5) - 0.025) < 1e-9);				// between the layers
		QVERIFY(fabs(distance(gaps, 0.0, 0.5, 0.25) - 0.05) < 1e-9);				// face of the prism
		QVERIFY(fabs(distance(gaps, 0.5, sqrt(0.75), 0.25) - 0.05) < 1e-9); // middle of the long edge
		QVERIFY(
			fabs(distance(gaps, 0.75, sqrt(3.0) / 4.0, 0.25) - 0.05) < 1e-9); // corner of turned pieces
		par->Set("transf_int_3", 3);
	}
}

void checkHyperbolicBeadwork(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the beads, compared with a list of the beads next to the corner in the middle
	{
		cFractalHyperbolicBeadwork formula;
		par->Set("transf_function_enabled", false);
		auto distance = [&](const sFractal &fractal, CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.dist = 1000.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		const double step = 2.0 * acosh(cos(M_PI / 4.0) / sin(M_PI / 5.0)) / 6.0;
		const double t = tanh(0.25 * step);
		for (const CVector4 &view : {CVector4(0.0, 0.0, 0.0, 0.0), CVector4(0.3, -0.15, 0.0, 0.0)})
		{
			par->Set("transf_offset_000", CVector3(view.x, view.y, 0.0));
			const sFractal fractal(par);
			std::vector<CVector4> beads; // center, radius
			for (int k = 0; k < 31; k++)
			{
				// position in the tiling, then moved to the view: (w - b) / (1 - conj(b) * w)
				const std::complex<double> b(view.x, view.y);
				std::complex<double> w = std::polar(tanh(0.5 * step * ((k + 4) / 5)), 0.4 * M_PI * (k % 5));
				w = (w - b) / (1.0 - std::conj(b) * w);
				const double m = std::norm(w);
				const double d = 1.0 - t * t * m;
				w *= (1.0 - t * t) / d;
				beads.push_back(CVector4(w.real(), w.imag(), 0.0, t * (1.0 - m) / d));
			}
			for (int i = 0; i < 300; i++)
			{
				const CVector4 point(
					0.8 * sin(1.1 * i), 0.8 * sin(1.7 * i + 1.0), 0.6 * sin(2.3 * i + 2.0), 0.0);
				double nearest = 1000.0;
				for (const CVector4 &bead : beads)
				{
					const CVector4 difference = point - CVector4(bead.x, bead.y, bead.z, 0.0);
					nearest = std::min(nearest, difference.Length() - bead.w);
				}
				QVERIFY(distance(fractal, point) < std::max(nearest, 0.0) + 1e-9);
			}
			// points on the top of the beads
			for (const CVector4 &bead : beads)
				QVERIFY(fabs(distance(fractal, CVector4(bead.x, bead.y, bead.w, 0.0))) < 1e-9);
		}
		// the plate
		par->Set("transf_offset_000", CVector3(0.0, 0.0, 0.0));
		par->Set("transf_function_enabled", true);
		const sFractal plate(par);
		QVERIFY(fabs(distance(plate, CVector4(1.03, 0.0, -0.15, 0.0)) - 0.1) < 1e-9);
		QVERIFY(fabs(distance(plate, CVector4(1.05, 0.0, -0.025, 0.0)) - 0.01) < 1e-9);
	}
}

void checkSixMirrors(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the accumulation points of the reflections
	{
		cFractalSixMirrors formula;
		auto distance = [&](const sFractal &fractal, CVector4 point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.dist = 1000.0;
			iterate(formula, fractal, point, point, &aux);
			return aux.dist;
		};
		// both heights are 0: unit sphere
		par->Set("transf_offset_02", 0.0);
		par->Set("transf_offset_p1", 0.0);
		const sFractal sphere(par);
		for (int i = 0; i < 300; i++)
		{
			const CVector4 point(
				1.2 * sin(1.1 * i), 1.2 * sin(1.7 * i + 1.0), 1.2 * sin(2.3 * i + 2.0), 0.0);
			QVERIFY(distance(sphere, point) < fabs(point.Length() - 1.0) + 1e-9);
		}
		QVERIFY(distance(sphere, CVector4(0.0, 0.0, -1.5, 0.0)) > 0.1);
		QVERIFY(distance(sphere, CVector4(0.0, 0.0, 0.0, 0.0)) > 0.05);

		// other heights: three corners where two planes and a ball meet, and their mirror images
		const double heights[3] = {0.0, 0.25, -0.2};
		par->Set("transf_offset_02", heights[1]);
		par->Set("transf_offset_p1", heights[2]);
		for (bool finite : {true, false})
		{
			par->Set("transf_function_enabled", finite);
			const sFractal fractal(par);
			std::vector<CVector4> corners;
			for (int i = 0; i < 3; i++)
			{
				const double x = 2.0 / 3.0 * cos(2.0 * M_PI * i / 3.0);
				const double y = 2.0 / 3.0 * sin(2.0 * M_PI * i / 3.0);
				for (int k = 0; k < 2; k++)
				{
					CVector4 corner(k == 0 ? x : -2.0 / 3.0 - x, y, heights[i], 0.0);
					if (finite)
					{
						corner.z -= 2.0 + (heights[1] + heights[2]) / 3.0;
						corner *= 4.0 / corner.Dot(corner);
						corner.z += 1.0;
					}
					corners.push_back(corner);
				}
			}
			for (const CVector4 &corner : corners)
			{
				for (int i = 0; i < 100; i++)
				{
					CVector4 difference(sin(1.1 * i), sin(1.7 * i + 1.0), sin(2.3 * i + 2.0), 0.0);
					difference *= pow(0.9, i);
					QVERIFY(distance(fractal, corner + difference) < difference.Length() + 1e-9);
				}
			}
		}
		par->Set("transf_function_enabled", true);
		par->Set("transf_offset_02", 0.2);
		par->Set("transf_offset_p1", 0.1);
	}
}

void checkCarvedShells(const std::shared_ptr<cParameterContainer> &par)
{
	// the solid is where |z| belongs to a shell and the iterated map is not larger than the limit
	{
		cFractalCarvedShells formula;
		for (const std::complex<double> &lambda :
			{std::complex<double>(0.0, 1.0), std::complex<double>(0.3, -0.2)})
		{
			par->Set("transf_offset_010", CVector3(lambda.real(), lambda.imag(), 0.0));
			const sFractal fractal(par);
			auto distance = [&](CVector4 point)
			{
				sExtendedAux aux = {};
				aux.DE = 1.0;
				aux.dist = 1000.0;
				iterate(formula, fractal, point, point, &aux);
				return aux.dist;
			};
			auto inside = [&](CVector4 point)
			{
				const double r = point.Length();
				for (int shell = 0; shell < 3; shell++)
				{
					if (fabs(r - 1.0 + 0.2 * shell) > 0.025) continue;
					std::complex<double> w = std::complex<double>(point.x, point.y) / (r - point.z);
					for (int k = 0; k < 3 - shell; k++)
					{
						// far away it only grows, and would overflow
						if (std::abs(w) > 1.0e6) return false;
						w = 0.5 * (w * w * w + lambda / (w * w * w));
					}
					return std::abs(w) <= 2.0;
				}
				return false;
			};
			int solid = 0;
			for (int i = 0; i < 2000; i++)
			{
				CVector4 point(sin(1.1 * i), sin(1.7 * i + 1.0), sin(2.3 * i + 2.0), 0.0);
				point *= (1.0 - 0.2 * (i % 3) + 0.03 * sin(3.1 * i)) / point.Length();
				const double d = distance(point);
				QCOMPARE(d < 1e-9, inside(point));
				if (d < 1e-9)
				{
					solid++;
					continue;
				}
				// nothing solid inside of the distance
				for (int k = 0; k < 20; k++)
				{
					CVector4 direction(
						sin(1.3 * k + i), sin(1.9 * k + 2.0 * i + 1.0), sin(2.7 * k + 3.0 * i + 2.0), 0.0);
					direction *= 0.9999 * d / direction.Length();
					QVERIFY(!inside(point + direction));
				}
			}
			QVERIFY(solid > 100);
		}
		par->Set("transf_offset_010", CVector3(0.0, 1.0, 0.0));
	}
}

void checkBicomplexNewton(const std::shared_ptr<cParameterContainer> &par)
{
	// the solid is where Newton's method finds the selected roots for both complex numbers
	{
		cFractalBicomplexNewton formula;
		auto root = [](std::complex<double> u)
		{
			for (int i = 0; i < 200; i++)
			{
				for (int k = 0; k < 3; k++)
					if (std::abs(u - std::polar(1.0, 2.0 * M_PI * k / 3.0)) < 0.001) return k;
				u -= (u * u * u - 1.0) / (3.0 * u * u);
			}
			return -1;
		};
		for (double cut : {0.0, 0.25})
		{
			par->Set("transf_scale_025", cut);
			const sFractal fractal(par);
			auto inside = [&](CVector4 p)
			{
				return p.Length() <= 1.5 && root(std::complex<double>(p.x - cut, p.y + p.z)) == 0
							 && root(std::complex<double>(p.x + cut, p.y - p.z)) == 1;
			};
			int solid = 0;
			for (int i = 0; i < 2000; i++)
			{
				const CVector4 point(sin(1.1 * i), sin(1.7 * i + 1.0), sin(2.3 * i + 2.0), 0.0);
				sExtendedAux aux = {};
				aux.DE = 1.0;
				aux.dist = 1000.0;
				iterate(formula, fractal, point, point, &aux);
				QCOMPARE(aux.dist < 1e-9, inside(point));
				if (aux.dist < 1e-9)
				{
					solid++;
					continue;
				}
				// nothing solid inside of the distance
				for (int k = 0; k < 20; k++)
				{
					CVector4 direction(
						sin(1.3 * k + i), sin(1.9 * k + 2.0 * i + 1.0), sin(2.7 * k + 3.0 * i + 2.0), 0.0);
					direction *= 0.9999 * aux.dist / direction.Length();
					QVERIFY(!inside(point + direction));
				}
			}
			QVERIFY(solid > 50);
		}
		par->Set("transf_scale_025", 0.25);
	}
}

void checkHopfIris(const std::shared_ptr<cParameterContainer> &par)
{
	// distance to the rings, compared with points on all rings
	cFractalHopfIris formula;
	std::vector<CVector4> points; // w: radius of the tube
	std::vector<int> ringOfPoint;
	auto addRings = [&](int rings, double angle, double shift, double thickness)
	{
		const double s = sin(angle * M_PI / 180.0), c = cos(angle * M_PI / 180.0);
		for (int j = 0; j < rings; j++)
		{
			const double f = 2.0 * M_PI * (j + shift) / rings;
			const int number = ringOfPoint.empty() ? 0 : ringOfPoint.back() + 1;
			// two directions in the plane of the ring
			const CVector3 u(0.0, sin(f), cos(f));
			const CVector3 v(c, s * cos(f), -s * sin(f));
			for (int k = 0; k < 2000; k++)
			{
				const double t = 2.0 * M_PI * k / 2000.0;
				const CVector3 p = u * (c / s) + (u * cos(t) + v * sin(t)) / s;
				points.push_back(CVector4(p, thickness / s));
				ringOfPoint.push_back(number);
			}
		}
	};
	for (int variant = 0; variant < 2; variant++)
	{
		// the default is one layer, the second variant has four nested layers
		const int layers = (variant == 0) ? 1 : 4;
		const double thickness = (variant == 0) ? 0.05 : 0.036;
		points.clear();
		ringOfPoint.clear();
		if (variant == 0)
		{
			addRings(12, 45.0, 0.0, thickness);
		}
		else
		{
			par->Set("transf_int_1", layers);
			par->Set("transf_angle_45", 35.0);
			par->Set("transf_angle_72", 72.5);
			par->Set("transf_offset_p05", thickness);
			for (int i = 0; i < layers; i++)
				addRings(12, 35.0 + 12.5 * i, (i % 2) * 0.5, thickness);
		}
		const sFractal fractal(par);
		auto distance = [&](const CVector3 &point)
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			iterate(formula, fractal, CVector4(point, 0.0), CVector4(point, 0.0), &aux);
			return aux.dist;
		};
		for (int i = 0; i < 200; i++)
		{
			const CVector3 point(i % 6 * 0.6 - 1.55, i / 6 % 6 * 0.9 - 2.2, i / 36 * 0.8 - 2.1);
			double nearest = 1e20;
			for (const CVector4 &p : points)
			{
				nearest = min(nearest, (p.GetXYZ() - point).Length() - p.w);
			}
			const double result = distance(point);
			QVERIFY(result <= nearest + 1e-9);
			QVERIFY(result > nearest - 0.002);
		}
		// Each point on a center line is inside of one tube only, and there is a gap to the others. The
		// tubes touch each other when a point of a center line is closer to another ring than two
		// radii.
		for (size_t i = 0; i < points.size(); i += 100)
		{
			QVERIFY(fabs(distance(points[i].GetXYZ()) + points[i].w) < 1e-9);
			for (size_t k = 0; k < points.size(); k += 5)
			{
				if (ringOfPoint[i] == ringOfPoint[k]) continue;
				QVERIFY((points[i].GetXYZ() - points[k].GetXYZ()).Length() > points[i].w + points[k].w);
			}
		}
	}
	// limits of the angle: 0 is treated like 3 degrees, 90 and more give the unit circle
	par->Set("transf_int_1", 1);
	for (double angle : {0.0, 90.0, 180.0})
	{
		par->Set("transf_angle_45", angle);
		const sFractal fractal(par);
		sExtendedAux aux = {};
		aux.DE = 1.0;
		iterate(formula, fractal, CVector4(0.0, 1.5, 0.0, 0.0), CVector4(), &aux);
		QVERIFY(std::isfinite(aux.dist));
		if (angle > 0.0) QVERIFY(fabs(aux.dist - (0.5 - 0.036)) < 1e-9);
	}
}

void checkSpiralBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	const CVector4 zero(0.0, 0.0, 0.0, 0.0);
	par->Set("transf_scale_5", 2.0);
	// power 4, k = 2, m = 0
	{
		const sFractal fractal(par);
		cFractalSpiralBulb formula;
		sExtendedAux first = {};
		first.DE = 1.0;
		first.const_c = points[0];
		const CVector4 h = iterate(formula, fractal, points[0], zero, &first);
		QVERIFY((h - CVector4(-0.029854696405, -0.408911600597, -0.268328157300, 0.0)).Length() < 1e-9);
		const int expected[4] = {7, 4, 3, 18};
		for (int i = 0; i < 4; i++)
		{
			CVector4 z = zero;
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = points[i];
			int escaped = 0;
			for (int n = 0; n < 500 && escaped == 0; n++)
			{
				aux.i = n;
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n + 1;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// m = 1
	{
		par->Set("transf_offset_0", 1.0);
		const sFractal fractal(par);
		cFractalSpiralBulb formula;
		sExtendedAux first = {};
		first.DE = 1.0;
		first.const_c = points[0];
		const CVector4 h = iterate(formula, fractal, points[0], zero, &first);
		QVERIFY((h - CVector4(-0.032847236748, -0.449899606143, -0.191341065719, 0.0)).Length() < 1e-9);
		const int expected[4] = {6, 4, 3, 12};
		for (int i = 0; i < 4; i++)
		{
			CVector4 z = zero;
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = points[i];
			int escaped = 0;
			for (int n = 0; n < 500 && escaped == 0; n++)
			{
				aux.i = n;
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n + 1;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// nothing breaks at the center and on the axis
	{
		const sFractal fractal(par);
		cFractalSpiralBulb formula;
		for (const CVector4 &point : {zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0),
					 CVector4(1.0, 0.0, 0.0, 0.0)})
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = point;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
	// without the extra term it is the ordinary Mandelbulb
	{
		par->Set("transf_scale_4", 8.0);
		par->Set("transf_scale_5", 0.0);
		par->Set("transf_offset_0", 0.0);
		par->Set("power", 8.0);
		const sFractal fractal(par);
		cFractalSpiralBulb formula;
		cFractalMandelbulb mandelbulb;
		for (const CVector4 &point : points)
		{
			CVector4 z1 = point;
			CVector4 z2 = point;
			sExtendedAux aux1 = {};
			sExtendedAux aux2 = {};
			aux1.DE = 1.0;
			aux2.DE = 1.0;
			for (int n = 0; n < 4 && z2.Length() < 10.0; n++)
			{
				aux1.i = n;
				aux2.i = n;
				aux2.r = z2.Length();
				z1 = iterate(formula, fractal, z1, point, &aux1);
				z2 = iterate(mandelbulb, fractal, z2, point, &aux2);
				QVERIFY((z1 - z2).Length() < 1e-9 * (1.0 + z2.Length()));
				QVERIFY(fabs(aux1.DE - aux2.DE) < 1e-9 * aux2.DE);
				if (aux2.DE > 1e6) break;
			}
		}
	}
}

void checkRadiusMemoryBulb(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	const CVector4 zero(0.0, 0.0, 0.0, 0.0);
	// power 4, memory 1.5: the second step uses the radius of the first one
	{
		const sFractal fractal(par);
		cFractalRadiusMemoryBulb formula;
		sExtendedAux first = {};
		first.DE = 1.0;
		CVector4 h = iterate(formula, fractal, points[0], points[0], &first);
		first.i = 1;
		h = iterate(formula, fractal, h, zero, &first);
		QVERIFY((h - CVector4(-0.350037628198, 0.200799293136, 0.051666995258, 0.0)).Length() < 1e-9);
		const int expected[4] = {5, 7, 3, 6};
		for (int i = 0; i < 4; i++)
		{
			CVector4 z = points[i];
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = points[i];
			int escaped = 0;
			for (int n = 0; n < 500 && escaped == 0; n++)
			{
				aux.i = n;
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n + 1;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// memory 2
	{
		par->Set("transf_scale_015", 2.0);
		const sFractal fractal(par);
		cFractalRadiusMemoryBulb formula;
		sExtendedAux first = {};
		first.DE = 1.0;
		CVector4 h = iterate(formula, fractal, points[0], points[0], &first);
		first.i = 1;
		h = iterate(formula, fractal, h, zero, &first);
		QVERIFY((h - CVector4(-0.215770891779, 0.123777100112, 0.031848672097, 0.0)).Length() < 1e-9);
		const int expected[4] = {5, 7, 3, 4};
		for (int i = 0; i < 4; i++)
		{
			CVector4 z = points[i];
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = points[i];
			int escaped = 0;
			for (int n = 0; n < 500 && escaped == 0; n++)
			{
				aux.i = n;
				z = iterate(formula, fractal, z, points[i], &aux);
				if (z.Length() > 10.0) escaped = n + 1;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// nothing breaks at the center and on the axis
	{
		const sFractal fractal(par);
		cFractalRadiusMemoryBulb formula;
		for (const CVector4 &point : {zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0),
					 CVector4(1.0, 0.0, 0.0, 0.0)})
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = point;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
	// without the extra term it is the ordinary Mandelbulb
	{
		par->Set("transf_pwr_4", 8.0);
		par->Set("transf_scale_015", 0.0);
		par->Set("power", 8.0);
		const sFractal fractal(par);
		cFractalRadiusMemoryBulb formula;
		cFractalMandelbulb mandelbulb;
		for (const CVector4 &point : points)
		{
			CVector4 z1 = point;
			CVector4 z2 = point;
			sExtendedAux aux1 = {};
			sExtendedAux aux2 = {};
			aux1.DE = 1.0;
			aux2.DE = 1.0;
			for (int n = 0; n < 4 && z2.Length() < 10.0; n++)
			{
				aux1.i = n;
				aux2.i = n;
				aux2.r = z2.Length();
				z1 = iterate(formula, fractal, z1, point, &aux1);
				z2 = iterate(mandelbulb, fractal, z2, point, &aux2);
				QVERIFY((z1 - z2).Length() < 1e-9 * (1.0 + z2.Length()));
				QVERIFY(fabs(aux1.DE - aux2.DE) < 1e-9 * aux2.DE);
				if (aux2.DE > 1e6) break;
			}
		}
	}
}

void checkTiltedHopfCubic(const std::shared_ptr<cParameterContainer> &par)
{
	const CVector4 points[4] = {CVector4(0.6, 0.3, -0.5, 0.0), CVector4(-0.7, 0.4, 0.2, 0.0),
		CVector4(0.3, -0.8, 0.6, 0.0), CVector4(0.1, 0.2, 0.95, 0.0)};
	const CVector4 zero(0.0, 0.0, 0.0, 0.0);
	// n = 3, tilt 45 degrees; the formula adds C itself
	{
		const sFractal fractal(par);
		cFractalTiltedHopfCubic formula;
		sExtendedAux first = {};
		first.DE = 1.0;
		first.const_c = points[0];
		const CVector4 h = iterate(formula, fractal, points[0], zero, &first);
		QVERIFY(
			(h - CVector4(0.440000000000, -0.048083261121, -0.679322033898, 0.678534873282)).Length()
			< 1e-9);
		const int expected[4] = {6, 4, 3, 9};
		for (int i = 0; i < 4; i++)
		{
			CVector4 z = points[i];
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = points[i];
			int escaped = 0;
			for (int n = 0; n < 500 && escaped == 0; n++)
			{
				aux.i = n;
				formula.FormulaCode(z, &fractal, aux);
				if (z.Length() > 10.0) escaped = n + 1;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// tilt 0
	{
		par->Set("transf_angle_45", 0.0);
		const sFractal fractal(par);
		cFractalTiltedHopfCubic formula;
		sExtendedAux first = {};
		first.DE = 1.0;
		first.const_c = points[0];
		const CVector4 h = iterate(formula, fractal, points[0], zero, &first);
		QVERIFY((h - CVector4(0.564, 0.102, -1.05, 0.0)).Length() < 1e-9);
		const int expected[4] = {5, 3, 3, 4};
		for (int i = 0; i < 4; i++)
		{
			CVector4 z = points[i];
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = points[i];
			int escaped = 0;
			for (int n = 0; n < 500 && escaped == 0; n++)
			{
				aux.i = n;
				formula.FormulaCode(z, &fractal, aux);
				if (z.Length() > 10.0) escaped = n + 1;
			}
			QCOMPARE(escaped, expected[i]);
		}
	}
	// nothing breaks at the center and on the axis
	{
		const sFractal fractal(par);
		cFractalTiltedHopfCubic formula;
		for (const CVector4 &point : {zero, CVector4(0.0, 0.0, 1.0, 0.0), CVector4(0.0, 0.0, -1.0, 0.0),
					 CVector4(1.0, 0.0, 0.0, 0.0)})
		{
			sExtendedAux aux = {};
			aux.DE = 1.0;
			aux.const_c = point;
			QVERIFY(std::isfinite(iterate(formula, fractal, point, zero, &aux).Length()));
			QVERIFY(std::isfinite(aux.DE));
		}
	}
}

void checkScaledDistance(const std::shared_ptr<cParameterContainer> &par)
{
	// a formula with its own distance can follow another one which has changed the scale
	{
		const sFractal fractal(par);
		auto check = [&](cAbstractFractal &formula)
		{
			for (int i = 0; i < 50; i++)
			{
				CVector4 point(sin(1.1 * i), sin(1.7 * i + 1.0), sin(2.3 * i + 2.0), 0.0);
				point *= 1.0 + sin(0.7 * i);
				double distance[2];
				for (int k = 0; k < 2; k++)
				{
					CVector4 z = point;
					sExtendedAux aux = {};
					aux.DE = (k == 0) ? 1.0 : 4.0;
					aux.dist = 1000.0;
					formula.FormulaCode(z, &fractal, aux);
					distance[k] = aux.dist;
				}
				QVERIFY2(fabs(4.0 * distance[1] - distance[0]) < 1.0e-9 * (1.0 + fabs(distance[0])),
					formula.getInternalName().c_str());
			}
		};
		{
			cFractalChiralSeedPod formula;
			check(formula);
		}
		{
			cFractalQuasicrystalChambers formula;
			check(formula);
		}
		{
			cFractalChebyshevChambers formula;
			check(formula);
		}
		{
			cFractalCapsuleRelief formula;
			check(formula);
		}
		{
			cFractalRomanesco formula;
			check(formula);
		}
		{
			cFractalAntoineNecklace formula;
			check(formula);
		}
		{
			cFractalSpherePacking formula;
			check(formula);
		}
		{
			cFractalHornedSphere formula;
			check(formula);
		}
		{
			cFractalCoilOfCoils formula;
			check(formula);
		}
		{
			cFractalLayeredCube formula;
			check(formula);
		}
		{
			cFractalTwindragonSolid formula;
			check(formula);
		}
		{
			cFractalHilbertFilament formula;
			check(formula);
		}
		{
			cFractalPorousReef formula;
			check(formula);
		}
		{
			cFractalBorromeanGalleries formula;
			check(formula);
		}
		{
			cFractalWedgeCrystal formula;
			check(formula);
		}
		{
			cFractalHyperbolicBeadwork formula;
			check(formula);
		}
		{
			cFractalSixMirrors formula;
			check(formula);
		}
		{
			cFractalCarvedShells formula;
			check(formula);
		}
		{
			cFractalBicomplexNewton formula;
			check(formula);
		}
		{
			cFractalHopfIris formula;
			check(formula);
		}
	}
}

} // namespace

void Test::newFormulas_data() const
{
	QTest::addColumn<int>("number");
	QTest::newRow("platonicBulb") << 0;
	QTest::newRow("morphBulb") << 1;
	QTest::newRow("lattesBulb") << 2;
	QTest::newRow("mcmullenBulb") << 3;
	QTest::newRow("blaschkeBulb") << 4;
	QTest::newRow("cyclicQuadratic") << 5;
	QTest::newRow("chiralSeedPod") << 6;
	QTest::newRow("quasicrystalChambers") << 7;
	QTest::newRow("chebyshevChambers") << 8;
	QTest::newRow("capsuleRelief") << 9;
	QTest::newRow("romanesco") << 10;
	QTest::newRow("antoineNecklace") << 11;
	QTest::newRow("spherePacking") << 12;
	QTest::newRow("hornedSphere") << 13;
	QTest::newRow("coilOfCoils") << 14;
	QTest::newRow("layeredCube") << 15;
	QTest::newRow("twindragonSolid") << 16;
	QTest::newRow("hilbertFilament") << 17;
	QTest::newRow("porousReef") << 18;
	QTest::newRow("borromeanGalleries") << 19;
	QTest::newRow("wedgeCrystal") << 20;
	QTest::newRow("hyperbolicBeadwork") << 21;
	QTest::newRow("sixMirrors") << 22;
	QTest::newRow("carvedShells") << 23;
	QTest::newRow("bicomplexNewton") << 24;
	QTest::newRow("hopfIris") << 25;
	QTest::newRow("spiralBulb") << 26;
	QTest::newRow("radiusMemoryBulb") << 27;
	QTest::newRow("tiltedHopfCubic") << 28;
	QTest::newRow("scaledDistance") << 29;
}

void Test::newFormulas() const
{
	QFETCH(int, number);
	using tCheck = void (*)(const std::shared_ptr<cParameterContainer> &);
	const std::vector<tCheck> checks({checkPlatonicBulb, checkMorphBulb, checkLattesBulb,
		checkMcmullenBulb, checkBlaschkeBulb, checkCyclicQuadratic, checkChiralSeedPod,
		checkQuasicrystalChambers, checkChebyshevChambers, checkCapsuleRelief, checkRomanesco,
		checkAntoineNecklace, checkSpherePacking, checkHornedSphere, checkCoilOfCoils, checkLayeredCube,
		checkTwindragonSolid, checkHilbertFilament, checkPorousReef, checkBorromeanGalleries,
		checkWedgeCrystal, checkHyperbolicBeadwork, checkSixMirrors, checkCarvedShells,
		checkBicomplexNewton, checkHopfIris, checkSpiralBulb, checkRadiusMemoryBulb,
		checkTiltedHopfCubic, checkScaledDistance});
	const std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	par->SetContainerName("fractal0");
	InitFractalParams(par);
	checks[number](par);
}
