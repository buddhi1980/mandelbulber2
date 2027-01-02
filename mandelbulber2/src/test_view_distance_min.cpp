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
 * test of the minimum view distance on the CPU
 */

#include <memory>

#include <QtTest/QtTest>

#include "calculate_distance.hpp"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "objects_tree.h"
#include "parameters.hpp"
#include "render_data.hpp"

// called by Test::schedulerLineNumberBounds()
void TestViewDistanceMin();

void TestViewDistanceMin()
{
	// a point inside of the default Mandelbulb, 0.75 from the camera, but not its center, where the
	// distance can't be calculated in every build
	const CVector3 camera(0.1, -0.55, 0.3);
	const CVector3 point(0.1, 0.2, 0.3);
	const double minimumDistances[] = {1e-15, 0.5, 1.0};
	double distances[3];
	for (int i = 0; i < 3; i++)
	{
		std::shared_ptr<cParameterContainer> par(new cParameterContainer());
		std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer());
		par->SetContainerName("main");
		InitParams(par);
		InitMaterialParams(1, par);
		for (int j = 0; j < parFractal->size(); j++)
		{
			parFractal->at(j)->SetContainerName(QString("fractal") + QString::number(j));
			InitFractalParams(parFractal->at(j));
		}
		InitNodeParams(1, par);
		par->Set("node_0001_definition", QString("bulb,1,%1,0,1,0").arg(int(enumNodeType::fractal)));
		par->Set("camera", camera);
		par->Set("view_distance_min", minimumDistances[i]);

		sRenderData renderData;
		cObjectsTree objectsTree;
		objectsTree.CreateNodeDataFromParameters(par);
		renderData.nodesDataForRendering = objectsTree.GetNodeDataListForRendering();
		const sParamRender params(
			par, &renderData.objectData, &renderData.nodesDataForRendering, parFractal);
		cHybridFractalSequences sequences;
		sequences.CreateSequences(par, parFractal, renderData.nodesDataForRendering);
		renderData.hybridFractalSequences = sequences;
		renderData.ValidateObjects();

		std::vector<ObjectTreeStackFrame> stack(
			GetObjectTreeRequiredStackDepth(renderData.nodesDataForRendering));
		sDistanceOut out;
		distances[i] = CalculateDistance(
			params, sequences, sDistanceIn(point, 0.001, false), &out, &renderData, &stack);
	}
	QVERIFY(distances[0] < 0.001);
	QCOMPARE(distances[1], distances[0]); // the point is farther than the minimum distance
	QCOMPARE(distances[2], 0.25);
}
