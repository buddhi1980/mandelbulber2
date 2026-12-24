/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2014-22 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * cLights class - container for light source definitions
 */

#include "lights.hpp"

#include <QSet>

#include "calculate_distance.hpp"
#include "common_math.h"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "global_data.hpp"
#include "light.h"
#include "parameters.hpp"
#include "random.hpp"
#include "render_data.hpp"
#include "system_data.hpp"
#include "write_log.hpp"

cLights::cLights() : QObject()
{
	numberOfLights = 0;
	lightsReady = false;
	isAnyLight = false;
}

cLights::cLights(const std::shared_ptr<cParameterContainer> _params,
	const std::shared_ptr<cFractalContainer> _fractal, bool loadTextures, bool quiet,
	bool useNetRender, struct sRenderData *renderData)
		: QObject()
{
	numberOfLights = 0;
	lightsReady = false;
	isAnyLight = false;
	dummyLight = cLight();
	Set(_params, _fractal, loadTextures, quiet, useNetRender, renderData);
}

cLights::~cLights()
{
	// nothing to delete
}

void cLights::Set(const std::shared_ptr<cParameterContainer> _params,
	const std::shared_ptr<cFractalContainer> _fractal, bool loadTextures, bool quiet,
	bool useNetRender, struct sRenderData *renderData)
{
	WriteLog("Preparation of lights started", 2);
	// move parameters from containers to structures
	std::unique_ptr<const sParamRender> params(new sParamRender(_params));
	cObjectsTree objectsTree;
	objectsTree.CreateNodeDataFromParameters(_params);
	std::vector<cObjectsTree::sNodeDataForRendering> nodes =
		objectsTree.GetNodeDataListForRendering();
	auto fractals = std::make_shared<cHybridFractalSequences>();
	fractals->CreateSequences(_params, _fractal, nodes);

	lights.clear();
	numberOfLights = 0;
	isAnyLight = false;

	// Map light number -> light node in the objects tree. A light node's objectId is
	// the light number N used in the lightN_* parameter keys; disabled nodes (and
	// nodes of disabled ancestors) are already absent from the rendering list, so
	// the tree Enable checkbox is the master switch for the light.
	QHash<int, const cObjectsTree::sNodeDataForRendering *> lightNodes;
	for (const auto &node : nodes)
	{
		if (node.type == enumNodeType::light)
		{
			lightNodes.insert(node.userObjectId, &node);
		}
	}

	// Light numbers that have a light node anywhere in the tree, including disabled
	// nodes and nodes under disabled ancestors (nodeDataMap holds all nodes, while
	// the rendering list keeps only the effective-enabled ones). Used to tell a
	// deliberately switched-off light (no warning) apart from a broken scene with a
	// defined light that has no node at all (warn).
	QSet<int> lightsWithNodes;
	for (const auto &node : objectsTree.GetNodeDataMap())
	{
		if (node.type == enumNodeType::light)
		{
			lightsWithNodes.insert(node.objectId);
		}
	}

	QList<QString> listOfParameters = _params->GetListOfParameters();
	for (auto &parameterName : listOfParameters)
	{
		const int lengthOfPrefix = 5;
		if (parameterName.left(lengthOfPrefix) == "light")
		{
			int positionOfDash = parameterName.indexOf('_');
			int lightIndex = parameterName.mid(lengthOfPrefix, positionOfDash - lengthOfPrefix).toInt();
			if (parameterName.mid(positionOfDash + 1) == "is_defined")
			{
				// Every defined light must have a light node in the objects tree: the tree
				// holds its world placement (position/rotation inheritance through groups).
				// Without a node the light is ignored (pre-tree scene files are migrated
				// at load time, so this only flags broken scenes). A light whose node
				// exists but is disabled in the tree is intentionally off and must not
				// produce a warning.
				auto nodeIt = lightNodes.constFind(lightIndex);
				if (nodeIt == lightNodes.constEnd())
				{
					if (!quiet && !lightsWithNodes.contains(lightIndex))
					{
						qWarning() << "Light" << lightIndex
											 << "is defined but has no light node in the objects tree; ignored";
					}
					continue;
				}
				const cObjectsTree::sNodeDataForRendering *lightNode = *nodeIt;

				cLight light(lightIndex, _params, loadTextures, quiet, useNetRender);
				// Bake the node's accumulated world transform into the light geometry so
				// that shaders and the OpenCL upload receive final world-space vectors.
				light.ApplyNodeTransform(
					lightNode->worldToLocalMatrix.InverseAffine(), lightNode->rotationMatrix);
				lights.push_back(light);
				isAnyLight = true;
				numberOfLights++;
			}
		}
	}

	int numberOfRandomLights = _params->Get<int>("random_lights_number");
	bool randomLightsEnabled = _params->Get<bool>("random_lights_group");

	// auto generated random lights
	if (randomLightsEnabled && numberOfRandomLights > 0)
	{
		numberOfLights += numberOfRandomLights;

		int randomSeed = _params->Get<int>("random_lights_random_seed");
		double maxDistanceFromFractal = _params->Get<double>("random_lights_max_distance_from_fractal");
		CVector3 randomLightsCenter = _params->Get<CVector3>("random_lights_distribution_center");
		double distributionRadius = _params->Get<double>("random_lights_distribution_radius");
		enumRandomLightsDistributionShape distributionShape =
			enumRandomLightsDistributionShape(_params->Get<int>("random_lights_distribution_shape"));
		double distributionMinorRadius =
			_params->Get<double>("random_lights_distribution_minor_radius");
		sRGBFloat commonColor = toRGBFloat(_params->Get<sRGB>("random_lights_color"));
		sRGBFloat commonColor2 = toRGBFloat(_params->Get<sRGB>("random_lights_color_2"));
		float lightsIntensity = _params->Get<double>("random_lights_intensity");
		float lightsSize = _params->Get<double>("random_lights_size");
		float lightsVisibility = _params->Get<double>("random_lights_visibility");
		float lightsSoftShadowCone = _params->Get<double>("random_lights_soft_shadow_cone");
		bool lightsPenetrating = _params->Get<bool>("random_lights_penetrating");
		bool lightsCastShadows = _params->Get<bool>("random_lights_cast_shadows");
		enumRandomLightsColoringType coloringType =
			enumRandomLightsColoringType(_params->Get<int>("random_lights_coloring_type"));

		sDistanceOut distanceOut;
		cRandom random;
		random.Initialize(randomSeed);

		// Traversal stack buffer for the random light placement distance queries.
		// Allocated once here (single-threaded scene preparation), not per query.
		std::vector<ObjectTreeStackFrame> objectStack;
		if (renderData)
		{
			objectStack.resize(GetObjectTreeRequiredStackDepth(renderData->nodesDataForRendering));
		}

		for (int i = 0; i < numberOfRandomLights; i++)
		{
			int trialNumber = 0;
			double radiusMultiplier = 1.0;
			double distance = 0;
			CVector3 position;

			// try random positioning of light, until distance to surface satisfies
			while (distance <= 0 || distance >= maxDistanceFromFractal * radiusMultiplier)
			{
				CVector3 rv =
					RandomPointInDistributionVolume(random, distributionShape, distributionMinorRadius);
				position = randomLightsCenter + rv * distributionRadius * radiusMultiplier;

				sDistanceIn distanceIn(position, 0.0, false);
				distance =
					CalculateDistance(*params, *fractals, distanceIn, &distanceOut, renderData, &objectStack);

				trialNumber++;
				if (trialNumber % 100 == 0) radiusMultiplier *= 1.01;
				if (trialNumber > 100000) break;
			}

			sRGBFloat colour;

			switch (coloringType)
			{
				case enumRandomLightsColoringType::random:
				{
					colour = sRGBFloat(float(random.Random(20000, 100000, 1)),
						float(random.Random(20000, 100000, 1)), float(random.Random(20000, 100000, 1)));
					double convertColorRatio = 1.0 / dMax(colour.R, colour.G, colour.B);
					colour.R *= convertColorRatio;
					colour.G *= convertColorRatio;
					colour.B *= convertColorRatio;
					break;
				}

				case enumRandomLightsColoringType::single: colour = commonColor; break;

				case enumRandomLightsColoringType::two:
				{
					double k = random.Random(0, 10000, 1) / 10000.0;
					double nk = 1.0 - k;
					colour.R = k * commonColor.R + nk * commonColor2.R;
					colour.G = k * commonColor.G + nk * commonColor2.G;
					colour.B = k * commonColor.B + nk * commonColor2.B;
					break;
				}

				case enumRandomLightsColoringType::distance:
				{
					double k = distance / maxDistanceFromFractal;
					double nk = 1.0 - k;
					colour.R = k * commonColor2.R + nk * commonColor.R;
					colour.G = k * commonColor2.G + nk * commonColor.G;
					colour.B = k * commonColor2.B + nk * commonColor.B;
					break;
				}

				default: colour = sRGBFloat(1.0, 1.0, 1.0); break;
			}

			double distanceLimited = max(0.1 * maxDistanceFromFractal, distance);
			double intensity = lightsIntensity * distanceLimited * distanceLimited;

			cLight newLight;

			newLight.position = position;
			newLight.color = colour;
			newLight.intensity = float(intensity);
			newLight.enabled = true;
			newLight.type = cLight::lightPoint;
			newLight.size = lightsSize;
			newLight.visibility = lightsVisibility;
			newLight.softShadowCone = lightsSoftShadowCone;
			newLight.penetrating = lightsPenetrating;
			newLight.castShadows = lightsCastShadows;
			newLight.decayFunction = cLight::lightDecay1R2;

			lights.push_back(newLight);

			isAnyLight = true;

			emit updateProgressAndStatus(QObject::tr("Positioning random lights"),
				QObject::tr("Positioned light %1 of %2")
					.arg(QString::number(i + 1), QString::number(numberOfRandomLights)),
				((i + 1.0) / numberOfRandomLights));

			if (systemData.globalStopRequest) break;
		}
	}

	lightsReady = true;

	WriteLog("Preparation of lights finished", 2);
}

CVector3 cLights::RandomPointInDistributionVolume(
	const cRandom &random, enumRandomLightsDistributionShape shape, double torusMinorRadius)
{
	// a box enclosing the shape, which is sampled until the point is inside the shape
	CVector3 boxSize(1.0, 1.0, 1.0);
	const double minorRadius = max(torusMinorRadius, 1e-3);
	if (shape == enumRandomLightsDistributionShape::torus)
	{
		boxSize = CVector3(1.0 + minorRadius, 1.0 + minorRadius, minorRadius);
	}

	CVector3 point;
	for (int trial = 0; trial < 100000; trial++)
	{
		point.x = random.DoubleRandom(-1.0, 1.0) * boxSize.x;
		point.y = random.DoubleRandom(-1.0, 1.0) * boxSize.y;
		point.z = random.DoubleRandom(-1.0, 1.0) * boxSize.z;

		bool inside = true;
		switch (shape)
		{
			case enumRandomLightsDistributionShape::sphere: inside = point.Length() <= 1.0; break;
			case enumRandomLightsDistributionShape::cylinder:
				inside = point.x * point.x + point.y * point.y <= 1.0;
				break;
			case enumRandomLightsDistributionShape::torus:
			{
				double ring = sqrt(point.x * point.x + point.y * point.y) - 1.0;
				inside = ring * ring + point.z * point.z <= minorRadius * minorRadius;
				break;
			}
			default: break;
		}
		if (inside) break;
	}
	return point;
}

const cLight *cLights::GetLight(const int index) const
{
	if (lightsReady)
	{
		if (index < numberOfLights)
		{
			return &(lights[index]);
		}
		else
		{
			qCritical() << "Tried to get light of wrong index. Index:" << index;
		}
	}
	else
	{
		qCritical() << "Lights not initialized";
	}
	return const_cast<cLight *>(&dummyLight);
}

QList<int> cLights::GetListOfLights(std::shared_ptr<cParameterContainer> params)
{
	QList<QString> listOfParameters = params->GetListOfParameters();

	static QList<int> listOfFoundLights;
	listOfFoundLights.clear();

	for (auto &parameterName : listOfParameters)
	{
		if (parameterName.left(5) == "light")
		{
			int positionOfDash = parameterName.indexOf('_');
			int lightIndex = parameterName.mid(5, positionOfDash - 5).toInt();
			if (listOfFoundLights.indexOf(lightIndex) < 0)
			{
				listOfFoundLights.append(lightIndex);
			}
		}
	}
	return listOfFoundLights;
}
