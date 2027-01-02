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
 * test for the source code of custom OpenCL formulas
 */

#include "test.hpp"

#include <memory>

#include <QDir>
#include <QFile>

#include "fractal_container.hpp"
#include "fractal_enums.h"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "material.h"
#include "objects_tree.h"
#include "opencl_engine_render_fractal.h"
#include "opencl_engine_render_nebula.h"
#include "opencl_global.h"
#include "parameters.hpp"
#include "render_data.hpp"
#include "system_directories.hpp"

void Test::customFormulaCodeOfOwnScene() const
{
#ifndef USE_OPENCL
	QSKIP("Custom formulas need OpenCL.");
#else
	// the code of a custom formula has to come from the own scene, not from a file which another
	// program instance (or an earlier scene) has written
	const QString oldFolder = systemDirectories.GetDataDirectoryHidden();
	const QString folder = testFolder() + QDir::separator();
	// sets the folder back at the end of the test, also when a check fails
	const std::shared_ptr<void> restoreFolder(
		nullptr, [oldFolder](void *) { systemDirectories.SetDataDirectoryHidden(oldFolder); });
	systemDirectories.SetDataDirectoryHidden(folder);
	QVERIFY(QDir().mkpath(systemDirectories.GetOpenCLTempFolder()));
	QVERIFY(QDir().mkpath(systemDirectories.GetOpenCLCacheFolder()));

	const QString formulaCode(
		"REAL4 CustomIteration(REAL4 z, __constant sFractalCl *fractal, sExtendedAuxCl *aux)\n"
		"{ return z; } // OWN SCENE\n");
	const QString combinedFileName = folder + "openclKernelCombined.cl";
	auto combinedCode = [combinedFileName]()
	{
		QFile file(combinedFileName);
		if (!file.open(QIODevice::ReadOnly)) return QString();
		return QString::fromUtf8(file.readAll());
	};

	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitMaterialParams(1, par);
	InitNodeParams(1, par);
	par->Set("opencl_mode", int(cOpenClEngineRenderFractal::clRenderEngineTypeFull));
	std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer());
	parFractal->ensureCapacity(1);
	parFractal->at(0)->SetContainerName("fractal0");
	InitFractalParams(parFractal->at(0));
	parFractal->at(0)->Set("formula", int(fractal::custom));

	for (bool nebula : {false, true})
	{
		for (bool validCode : {true, false})
		{
			parFractal->at(0)->Set("formula_code", validCode ? formulaCode : QString("// nothing"));
			QFile::remove(combinedFileName);

			std::shared_ptr<sRenderData> renderData(new sRenderData);
			std::shared_ptr<sParamRender> params(new sParamRender(par, &renderData->objectData));
			cObjectsTree tree;
			tree.CreateNodeDataFromParameters(par);
			renderData->nodesDataForRendering = tree.GetNodeDataListForRendering();
			std::shared_ptr<cHybridFractalSequences> sequences(new cHybridFractalSequences());
			sequences->CreateSequences(par, parFractal, renderData->nodesDataForRendering);
			CreateMaterialsVector(par, &renderData->materials, false, true, false);
			renderData->ValidateObjects();

			// a file of another program instance
			auto writeOtherFile = []()
			{
				QFile file(systemDirectories.GetOpenCLTempFolder() + QDir::separator() + "custom0.cl");
				if (file.open(QIODevice::WriteOnly)) file.write("// OTHER SCENE\n");
			};

			// only the source code is checked, so it works also without an OpenCL device
			if (nebula)
			{
				cOpenClEngineRenderNebula *engine = gOpenCl->openclEngineRenderNebula;
				engine->Lock();
				engine->SetParameters(par, parFractal, params, sequences, *sequences);
				writeOtherFile();
				engine->LoadSourcesAndCompile(par);
				engine->ReleaseMemory();
				engine->Unlock();
			}
			else
			{
				cOpenClEngineRenderFractal *engine = gOpenCl->openClEngineRenderFractal;
				engine->Lock();
				engine->SetParameters(par, parFractal, params, sequences, renderData, false);
				writeOtherFile();
				engine->LoadSourcesAndCompile(par);
				engine->ReleaseMemory();
				engine->Unlock();
			}
			const QString code = combinedCode();
			QVERIFY2(!code.contains("OTHER SCENE"), nebula ? "nebula engine" : "fractal engine");
			QCOMPARE(code.contains("OWN SCENE"), validCode);
		}
	}
#endif
}
