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
 * Test of the choice of the fractal which gives the color of primitives
 */

#include <memory>
#include <vector>

#include <QtTest>

#include "fractal_container.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "objects_tree.h"
#include "parameters.hpp"
#include "primitive_item.h"

void TestPrimitiveFractalColoring();

void TestPrimitiveFractalColoring()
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
	parFractal->at(0)->Set("formula", int(fractal::mandelbulb));
	parFractal->at(1)->Set("formula", int(fractal::mandelbox));

	const QStringList names = {"primitive_sphere_1", "primitive_box_1"};
	InitPrimitiveParams(sPrimitiveItem(fractal::objSphere, 1, names[0], "sphere", 11, true), par);
	InitPrimitiveParams(sPrimitiveItem(fractal::objBox, 1, names[1], "box", 12, true), par);
	par->Set(names[0] + "_object_id", 11);
	par->Set(names[1] + "_object_id", 12);

	// disabled by default, not saved as a modified parameter
	const QString parameterName = names[0] + "_fractal_coloring";
	QCOMPARE(par->Get<bool>(parameterName), false);
	QVERIFY(par->isDefaultValue(parameterName));

	for (int i = 1; i <= 5; i++)
		InitNodeParams(i, par);
	const QString node("node %1,%1,%2,%3,%4,%1");
	par->Set("node_0001_definition", node.arg(1).arg(int(enumNodeType::primitive)).arg(0).arg(11));
	par->Set("node_0002_definition", node.arg(2).arg(int(enumNodeType::fractal)).arg(0).arg(1));
	par->Set("node_0003_definition", node.arg(3).arg(int(enumNodeType::hybrid)).arg(0).arg(-1));
	par->Set("node_0004_definition", node.arg(4).arg(int(enumNodeType::fractal)).arg(3).arg(2));
	par->Set("node_0005_definition", node.arg(5).arg(int(enumNodeType::primitive)).arg(0).arg(12));

	// index of the sequence of each node, in the order of the tree
	const auto sequenceIndexes = [&]()
	{
		cObjectsTree tree;
		tree.CreateNodeDataFromParameters(par);
		std::vector<cObjectsTree::sNodeDataForRendering> nodes = tree.GetNodeDataListForRendering();
		cHybridFractalSequences sequences;
		sequences.CreateSequences(par, parFractal, nodes);
		QList<int> indexes;
		for (const auto &item : nodes)
			indexes.append(item.hybridSequenceIndex);
		return indexes;
	};

	QCOMPARE(sequenceIndexes(), QList<int>({-1, 0, 1, -1, -1}));

	// only the primitive with the enabled option gets the first fractal
	par->Set(names[1] + "_fractal_coloring", true);
	QCOMPARE(sequenceIndexes(), QList<int>({-1, 0, 1, -1, 0}));
	par->Set(names[0] + "_fractal_coloring", true);
	QCOMPARE(sequenceIndexes(), QList<int>({0, 0, 1, -1, 0}));

	// disabled nodes are not in the list; without the first fractal the hybrid is used
	par->Set("node_0002_enabled", false);
	QCOMPARE(sequenceIndexes(), QList<int>({0, 0, -1, 0}));

	// no enabled fractal: plain color of the material
	par->Set("node_0003_enabled", false);
	par->Set("node_0004_enabled", false);
	QCOMPARE(sequenceIndexes(), QList<int>({-1, -1}));
}
