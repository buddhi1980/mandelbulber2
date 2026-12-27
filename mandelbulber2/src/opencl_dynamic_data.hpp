/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2017-21 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * opencl dynamic data for transferring to the worker device
 */

#ifndef MANDELBULBER2_SRC_OPENCL_DYNAMIC_DATA_HPP_
#define MANDELBULBER2_SRC_OPENCL_DYNAMIC_DATA_HPP_

#include <map>

#include "include_header_wrapper.hpp"
#include "objects_tree.h"
#include "opencl_abstract_dynamic_data.h"

class cMaterial;
struct sVectorsAround;
class cLights;
class cPrimitives;
class cObjectData;
struct sParamRender;
class cHybridFractalSequences;

#ifdef USE_OPENCL
class cOpenClDynamicData : public cOpenClAbstractDynamicData
{
public:
	cOpenClDynamicData(int numberOfItems);
	~cOpenClDynamicData();

	void SetDoublePrecision(bool enabled) { doublePrecision = enabled; }
	bool GetDoublePrecision() const { return doublePrecision; }

	int BuildMaterialsData(const std::vector<cMaterial> &materials,
		const QMap<QString, int> &textureIndexes); // returns array size
	void BuildAOVectorsData(const sVectorsAround *AOVectors, int verctorsCount);
	void BuildLightsData(const cLights *lights, const QMap<QString, int> &textureIndexes);
	QString BuildPrimitivesData(const cPrimitives *primitives); // return definesCollector;
	void BuildObjectsData(const std::vector<cObjectData> *objectData);
	void BuildNodesData(const std::vector<cObjectsTree::sNodeDataForRendering> *nodesData);
	void BuildHybridSequencesData(const cHybridFractalSequences *hybridSequences);
	void BuildFractalData(const cHybridFractalSequences *hybridSequences);
	void BuildNebulaGradientsData(const sParamRender *params);
	void BuildNebulaSequenceData(const cHybridFractalSequences *hybridSequences);

public:
	const int materialsItemIndex = 0;
	const int AOVectorsItemIndex = 1;
	const int lightsItemIndex = 2;
	const int primitivesItemIndex = 3;
	const int objectsItemIndex = 4;
	const int nodesItemIndex = 5;
	const int hybridSequencesItemIndex = 6;
	const int fractalsItemIndex = 7;

	const int nebulaGradientsItemIndex = 0; // only one data set for nebulas
	const int nebulaSequencesItemIndex = 1; // only one data set for nebulas

private:
	template <typename Policy>
	int BuildMaterialsDataImpl(const std::vector<cMaterial> &materials,
		const QMap<QString, int> &textureIndexes);
	template <typename Policy>
	void BuildAOVectorsDataImpl(const sVectorsAround *AOVectors, int vectorsCount);
	template <typename Policy>
	void BuildLightsDataImpl(const cLights *lights, const QMap<QString, int> &textureIndexes);
	template <typename Policy>
	QString BuildPrimitivesDataImpl(const cPrimitives *primitivesContainer);
	template <typename Policy>
	void BuildObjectsDataImpl(const std::vector<cObjectData> *objectData);
	template <typename Policy>
	void BuildNodesDataImpl(const std::vector<cObjectsTree::sNodeDataForRendering> *nodesData);
	template <typename Policy>
	void BuildHybridSequencesDataImpl(const cHybridFractalSequences *hybridSequences);
	template <typename Policy>
	void BuildFractalDataImpl(const cHybridFractalSequences *hybridSequences);

	bool doublePrecision = false;
}; // class cOpenClDynamicData

#endif // USE_OPENCL

#endif /* MANDELBULBER2_SRC_OPENCL_DYNAMIC_DATA_HPP_ */
