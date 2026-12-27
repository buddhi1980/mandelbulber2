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
 * unit tests for the number of calculated iterations in the statistics
 */

#include "test.hpp"

#include <functional>
#include <memory>
#include <vector>

#include "cimage.hpp"
#include "common_params.hpp"
#include "compute_fractal.hpp"
#include "fractal_container.hpp"
#include "global_data.hpp"
#include "initparameters.hpp"
#include "material.h"
#include "parameters.hpp"
#include "render_job.hpp"
#include "rendering_configuration.hpp"
#include "settings.hpp"
#include "statistics.h"

#include "formula/definition/abstract_fractal.h"

namespace
{
// scales the point and counts how often it was really called
class cCountingFormula : public cAbstractFractal
{
public:
	void FormulaCode(CVector4 &z, const sFractal *, sExtendedAux &) override
	{
		calls++;
		z *= factor;
	}
	int calls = 0;
	double factor = 1.0;
};
} // namespace

void Test::iterationCounter() const
{
	const int maxiter = 10;
	cCountingFormula formula;

	cHybridFractalSequences::sFractalData fractalData{};
	// sFractal() sets nothing, and formula 'none' would not be calculated
	fractalData.fractalParameters.formula = fractal::mandelbulb;
	fractalData.formulaWeight = 1.0;
	fractalData.bailout = 100.0;
	fractalData.checkForBailout = true;
	fractalData.fractalFormulaObject = &formula;

	cHybridFractalSequences::sSequence sequence;
	sequence.formulaMaxiter = maxiter;
	sequence.tableLength = maxiter * 5;
	sequence.length = maxiter;
	sequence.seqence.assign(sequence.tableLength, 0);
	sequence.fractData.push_back(fractalData);

	sCommonParams common{};
	const sFractalIn in(CVector3(1.0, 0.0, 0.0), 0, -1, 1, 0, &common, -1, false);
	sFractalOut out;

	// the orbit never escapes: 'iters' is one more than the limit, which marks such a point
	Compute<fractal::calcModeNormal>(&sequence, in, &out);
	QCOMPARE(formula.calls, maxiter);
	QCOMPARE(out.iters, maxiter + 1);
	QCOMPARE(out.calculatedIters, formula.calls);

	// 2^7 is the first value above the bailout
	formula.calls = 0;
	formula.factor = 2.0;
	Compute<fractal::calcModeNormal>(&sequence, in, &out);
	QCOMPARE(formula.calls, 7);
	QCOMPARE(out.iters, 7);
	QCOMPARE(out.calculatedIters, formula.calls);

	// the sequence ends after 5 iterations
	formula.calls = 0;
	formula.factor = 1.0;
	sequence.seqence[5] = -1;
	Compute<fractal::calcModeNormal>(&sequence, in, &out);
	QCOMPARE(formula.calls, 5);
	QCOMPARE(out.iters, 1);
	QCOMPARE(out.calculatedIters, formula.calls);
}

// renders a small image of the default scene, which is a Mandelbulb, and returns its statistics
static void renderForStatistics(
	const std::function<void(cParameterContainer *)> &changeParameters, cStatistics *statistics)
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitNodeParams(1, par);
	InitMaterialParams(1, par);
	for (int i = 0; i < fractPar->size(); i++)
	{
		fractPar->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(fractPar->at(i));
	}
	cSettings settings(cSettings::formatCondensedText);
	settings.BeQuiet(true);
	settings.LoadFromString(
		"# Mandelbulber settings file\n# version 2.35\n# only modified parameters\n"
		"[main_parameters]\n");
	QVERIFY(settings.Decode(par, fractPar));
	par->Set("image_width", 40);
	par->Set("image_height", 40);
	par->Set("opencl_enabled", false);
	changeParameters(par.get());

	bool stopRequest = false;
	std::shared_ptr<cImage> image(new cImage(40, 40));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();
	cRenderJob renderJob(par, fractPar, image, 1, &stopRequest);
	QVERIFY(renderJob.Init(cRenderJob::still, config));
	QVERIFY(renderJob.Execute());
	*statistics = renderJob.GetStatistics();
}

void Test::iterationCounterOrbitTraps() const
{
	cStatistics without;
	cStatistics withLights;
	renderForStatistics([](cParameterContainer *) {}, &without);
	renderForStatistics(
		[](cParameterContainer *par)
		{
			par->Set("fake_lights_enabled", true);
			par->Set("fake_lights_color_2_enabled", true);
			par->Set("fake_lights_color_3_enabled", true);
		},
		&withLights);
	QVERIFY(without.totalNumberOfIterations > 0);
	// every light colour needs at least four more orbits for each shaded point; the numbers of two
	// renders of the same scene differ a little
	QVERIFY2(withLights.totalNumberOfIterations > 2 * without.totalNumberOfIterations,
		qPrintable(QString("%1 iterations with and %2 without orbit trap lights")
				.arg(withLights.totalNumberOfIterations)
				.arg(without.totalNumberOfIterations)));
}

void Test::iterationCounterHistogram() const
{
	// the limit of the object is much lower than N, which is the size of the histogram
	const int maxiter = 5;
	cStatistics statistics;
	renderForStatistics(
		[maxiter](cParameterContainer *par)
		{
			par->Set("node_0001_formula_maxiter", maxiter);
			// the rays end at a point which doesn't escape
			par->Set("iteration_threshold_mode", true);
		},
		&statistics);
	const cHistogram &histogram = statistics.histogramIterations;
	QVERIFY(histogram.GetSize() > maxiter + 1);
	QVERIFY(histogram.GetHist(maxiter) > 0);
	for (int i = maxiter + 1; i <= histogram.GetSize(); i++)
		QCOMPARE(int(histogram.GetHist(i)), 0);
}
