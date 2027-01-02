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
 * test of the mesh color of moved objects
 */

#include <algorithm>
#include <memory>

#include <QtTest/QtTest>

#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "marchingcubes.h"
#include "material.h"
#include "objects_tree.h"
#include "parameters.hpp"
#include "render_data.hpp"

// called by Test::colorGradientFromString()
void TestMeshObjectColor();

// color indices of a Mandelbulb, optionally moved and behind another object in the list
static std::vector<double> MeshColors(double shift, bool otherObject)
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitMaterialParams(1, par);
	for (int i = 0; i < parFractal->size(); i++)
	{
		parFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(parFractal->at(i));
	}
	InitNodeParams(1, par);
	InitNodeParams(2, par);
	const int type = int(enumNodeType::fractal);
	par->Set("node_0001_definition", QString("other,1,%1,0,1,0").arg(type));
	par->Set("node_0001_enabled", otherObject);
	par->Set("node_0002_definition", QString("bulb,2,%1,0,2,1").arg(type));
	par->Set("node_0002_position", CVector3(shift, 0.0, 0.0));
	par->Set("node_0002_formula_maxiter", 4);
	parFractal->at(0)->Set("formula", int(fractal::mengerSponge));
	parFractal->at(1)->Set("formula", int(fractal::mandelbulb));
	par->Set("mesh_color", true);
	par->Set("opencl_enabled", false);

	std::shared_ptr<sRenderData> renderData(new sRenderData);
	cObjectsTree objectsTree;
	objectsTree.CreateNodeDataFromParameters(par);
	renderData->nodesDataForRendering = objectsTree.GetNodeDataListForRendering();
	std::shared_ptr<cHybridFractalSequences> sequences(new cHybridFractalSequences());
	sequences->CreateSequences(par, parFractal, renderData->nodesDataForRendering);
	std::shared_ptr<sParamRender> params(
		new sParamRender(par, &renderData->objectData, &renderData->nodesDataForRendering, parFractal));
	// the object ids are known now, so the sequences are created again like in cMeshExport
	renderData->hybridFractalSequences.CreateSequences(
		par, parFractal, renderData->nodesDataForRendering);
	CreateMaterialsVector(par, &renderData->materials, false, true, false);
	renderData->ValidateObjects();

	bool stop = false;
	std::vector<double> vertices;
	std::vector<long long> polygons;
	std::vector<double> colorIndices;
	// no vertex on an axis of the Mandelbulb, where the distance can't be calculated in every build
	const CVector3 center(shift + 0.013, 0.027, 0.041);
	const CVector3 limit(1.5, 1.5, 1.5);
	MarchingCubes marchingCubes(par, parFractal, params, sequences, renderData, 12, 12, 12,
		center - limit, center + limit, 0.05, &stop, vertices, polygons, colorIndices);
	marchingCubes.RunMarchingCube();
	return colorIndices;
}

void TestMeshObjectColor()
{
	const std::vector<double> expected = MeshColors(0.0, false);
	QVERIFY(expected.size() > 100);
	QVERIFY(*std::max_element(expected.begin(), expected.end())
					> *std::min_element(expected.begin(), expected.end()) + 1.0);
	for (bool otherObject : {false, true})
	{
		const std::vector<double> colors = MeshColors(8.0, otherObject);
		QCOMPARE(colors.size(), expected.size());
		for (size_t i = 0; i < colors.size(); i++)
			QVERIFY2(fabs(colors[i] - expected[i]) < 0.01,
				qPrintable(QString("vertex %1: color index %2 instead of %3")
						.arg(i)
						.arg(colors[i])
						.arg(expected[i])));
	}
}
