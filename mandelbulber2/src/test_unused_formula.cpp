/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Test of the distance estimation of a hybrid with a formula which is never used
 */

#include <memory>
#include <vector>

#include <QtTest>

#include "fractal_container.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "objects_tree.h"
#include "parameters.hpp"

void TestUnusedFormula();

void TestUnusedFormula()
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	par->SetContainerName("main");
	InitParams(par);
	std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer());
	parFractal->ensureCapacity(2);
	for (int i = 0; i < 2; i++)
	{
		parFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(parFractal->at(i));
	}
	for (int i = 1; i <= 3; i++)
		InitNodeParams(i, par);
	const QString node("node %1,%1,%2,%3,%4,%1");
	par->Set("node_0001_definition", node.arg(1).arg(int(enumNodeType::hybrid)).arg(0).arg(-1));
	par->Set("node_0002_definition", node.arg(2).arg(int(enumNodeType::fractal)).arg(1).arg(1));
	par->Set("node_0003_definition", node.arg(3).arg(int(enumNodeType::fractal)).arg(1).arg(2));

	const int logarithmic = int(fractal::logarithmicDEFunction);
	const int linear = int(fractal::linearDEFunction);
	const int custom = int(fractal::customDEFunction);
	const int analytic = int(fractal::analyticDEType);
	const int delta = int(fractal::deltaDEType);

	struct sCase
	{
		const char *name;
		fractal::enumFractalFormula first;
		fractal::enumFractalFormula second;
		int secondStart;
		int maxiter;
		bool thresholdMode;
		int selectedFunction;
		int expectedFunction;
		int expectedType;
	};
	const std::vector<sCase> cases = {
		// the second formula starts after the last iteration
		{"mandelbox, N 2", fractal::mandelbulb, fractal::mandelbox, 20, 2, false, 0, logarithmic,
			analytic},
		{"mandelbox, N 250", fractal::mandelbulb, fractal::mandelbox, 5000, 250, false, 0, logarithmic,
			analytic},
		{"mandelbox, start = N", fractal::mandelbulb, fractal::mandelbox, 5, 5, false, 0, logarithmic,
			analytic},
		{"dIFS", fractal::mandelbulb, fractal::dIFSAmazingIfs, 20, 2, false, 0, logarithmic, analytic},
		{"delta DE", fractal::mandelbulb, fractal::aexionOctopusMod, 20, 2, false, 0, logarithmic,
			analytic},
		{"delta DE, selected function", fractal::mandelbulb, fractal::aexionOctopusMod, 20, 2, false,
			linear, linear, analytic},
		// the second formula is used
		{"used mandelbox", fractal::mandelbulb, fractal::mandelbox, 1, 2, false, 0, linear, analytic},
		{"used in the last iteration", fractal::mandelbulb, fractal::mandelbox, 249, 250, false, 0,
			linear, analytic},
		{"used dIFS", fractal::mandelbulb, fractal::dIFSAmazingIfs, 1, 2, false, 0, custom, analytic},
		{"used delta DE", fractal::mandelbulb, fractal::aexionOctopusMod, 1, 2, false, 0, logarithmic,
			delta},
		{"used delta DE, selected function", fractal::mandelbulb, fractal::aexionOctopusMod, 1, 2,
			false, linear, linear, delta},
		// the iteration threshold mode calculates up to 5 * N iterations
		{"threshold mode, used", fractal::mandelbulb, fractal::mandelbox, 7, 2, true, 0, linear,
			analytic},
		{"threshold mode, not used", fractal::mandelbulb, fractal::mandelbox, 20, 2, true, 0,
			logarithmic, analytic},
		// no real formula is used: every formula counts
		{"nothing used", fractal::none, fractal::mandelbulb, 5000, 2, false, 0, logarithmic, analytic},
	};

	parFractal->at(1)->Set("formula_iterations", 5);
	for (const sCase &testCase : cases)
	{
		parFractal->at(0)->Set("formula", int(testCase.first));
		// 'none' keeps its place in the table for the whole length
		parFractal->at(0)->Set("formula_iterations", testCase.first == fractal::none ? 1000 : 1);
		parFractal->at(1)->Set("formula", int(testCase.second));
		parFractal->at(1)->Set("formula_start_iteration", testCase.secondStart);
		parFractal->at(1)->Set("formula_stop_iteration", 65536);
		par->Set("node_0001_formula_maxiter", testCase.maxiter);
		par->Set("iteration_threshold_mode", testCase.thresholdMode);
		par->Set("delta_DE_function", testCase.selectedFunction);

		cObjectsTree tree;
		tree.CreateNodeDataFromParameters(par);
		std::vector<cObjectsTree::sNodeDataForRendering> nodes = tree.GetNodeDataListForRendering();
		cHybridFractalSequences sequences;
		sequences.CreateSequences(par, parFractal, nodes);
		QCOMPARE(sequences.GetNumberOfSequences(), 1);
		const cHybridFractalSequences::sSequence *sequence = sequences.GetSequence(0);
		QCOMPARE(int(sequence->fractData.size()), 2);
		QCOMPARE(sequence->formulaMaxiter, testCase.maxiter);
		QVERIFY2(int(sequence->DEFunctionType) == testCase.expectedFunction, testCase.name);
		QVERIFY2(int(sequence->DEType) == testCase.expectedType, testCase.name);
	}
}
