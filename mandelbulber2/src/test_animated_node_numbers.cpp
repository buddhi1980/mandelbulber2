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
 * unit test for the numbers of new objects when removed objects are still animated
 */

#include "test.hpp"

#include <algorithm>
#include <memory>

#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "keyframes.hpp"
#include "lights.hpp"
#include "object_node_type.h"
#include "parameters.hpp"
#include "primitives.h"

#include "qt/objects_tree_widget.h"

namespace
{
// scene with the lights 1 and 4 in the nodes 2 and 5; light 2 was animated and removed
std::shared_ptr<cParameterContainer> SceneWithLights(
	std::shared_ptr<const cParameterContainer> empty)
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer(*empty));
	for (int i : {1, 4})
	{
		InitNodeParams(i + 1, par);
		InitLightParams(i, par);
		par->Set(QString("light%1_is_defined").arg(i), true);
		par->Set(QString("node_000%1_definition").arg(i + 1),
			QString("light, %1, %2, 0, %3").arg(i + 1).arg(int(enumNodeType::light)).arg(i));
	}

	std::shared_ptr<cParameterContainer> parOld(new cParameterContainer(*empty));
	InitLightParams(2, parOld);
	gKeyframes.reset(new cKeyframes());
	gKeyframes->AddAnimatedParameter(
		"light2_intensity", parOld->GetAsOneParameter("light2_intensity"), parOld);
	return par;
}

QList<int> SortedLights(std::shared_ptr<cParameterContainer> par)
{
	QList<int> lights = cLights::GetListOfLights(par);
	std::sort(lights.begin(), lights.end());
	return lights;
}
} // namespace

// The tracks of a removed object stay in the animation table until it is refreshed. A new object
// with the same number would move along the old path.
void Test::animatedNodeNumbers() const
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitNodeParams(1, par);
	InitMaterialParams(1, par);
	par->Set("node_0001_definition",
		QString("sphere, 1, %1, 0, 1000").arg(int(enumNodeType::primitive)));
	const sPrimitiveItem sphere(fractal::objSphere, 1, "primitive_sphere_1", "sphere");
	InitPrimitiveParams(sphere, par);
	par->Set("primitive_sphere_1_object_id", 1000);

	const std::shared_ptr<cKeyframes> oldKeyframes = gKeyframes;
	auto duplicatedNode = [&](const QStringList &animated)
	{
		std::shared_ptr<cParameterContainer> parCopy(new cParameterContainer(*par));
		// objects 2 and 3 were animated and removed
		std::shared_ptr<cParameterContainer> parOld(new cParameterContainer(*par));
		for (int i : {2, 3})
		{
			InitNodeParams(i, parOld);
			InitPrimitiveParams(sPrimitiveItem(fractal::objSphere, i,
														QString("primitive_sphere_%1").arg(i), "sphere"),
				parOld);
		}
		gKeyframes.reset(new cKeyframes());
		for (const QString &name : animated)
			gKeyframes->AddAnimatedParameter(name, parOld->GetAsOneParameter(name), parOld);

		cObjectsTreeWidget::sDuplicateNodeInfo info;
		info.nodeId = 1;
		info.nodeType = int(enumNodeType::primitive);
		info.objectId = 1000;
		info.primTypeName = "sphere";
		info.name = "sphere";
		info.parentId = 0;
		const int newId = cObjectsTreeWidget::DuplicateNodesInParams({info}, parCopy, fractPar);
		return qMakePair(
			newId, cPrimitives::NewPrimitiveIndex("sphere", cPrimitives::GetListOfPrimitives(par)));
	};

	const auto withoutTracks = duplicatedNode({});
	const auto withTracks =
		duplicatedNode({"node_0002_position", "node_0003_rotation", "primitive_sphere_2_radius"});

	// both lights are duplicated at once
	const std::shared_ptr<cParameterContainer> duplicatedLights = SceneWithLights(par);
	QList<cObjectsTreeWidget::sDuplicateNodeInfo> lightNodes;
	for (int i : {1, 4})
		lightNodes.append({i + 1, int(enumNodeType::light), i, QString(), "light", 0});
	cObjectsTreeWidget::DuplicateNodesInParams(lightNodes, duplicatedLights, fractPar);

	const int newLight = cObjectsTreeWidget::GetFreeLightNumber({}, SceneWithLights(par));
	gKeyframes = oldKeyframes;

	QCOMPARE(withoutTracks.first, 2);
	QCOMPARE(withoutTracks.second, 2);
	QCOMPARE(withTracks.first, 4);
	QCOMPARE(withTracks.second, 3);
	QCOMPARE(SortedLights(duplicatedLights), QList<int>({1, 3, 4, 5}));
	QCOMPARE(newLight, 3);
}
