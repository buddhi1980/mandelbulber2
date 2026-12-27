/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-21 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Stanislaw Adaszewski, Sebastian Jennen (jenzebas@gmail.com)
 *
 * cMeshExport - exports the fractal volume in ply format.
 */

#include "mesh_export.hpp"

#include <memory>
#include <vector>

#include "calculate_distance.hpp"
#include "common_math.h"
#include "compute_fractal.hpp"
#include "file_image.hpp"
#include "file_mesh.hpp"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "global_data.hpp"
#include "initparameters.hpp"
#include "marchingcubes.h"
#include "material.h"
#include "render_data.hpp"
#include "wait.hpp"
#include "write_log.hpp"

cMeshExport::cMeshExport(int w, int h, int l, CVector3 limitMin, CVector3 limitMax,
	QString outputFileName, int maxIter, MeshFileSave::structSaveMeshConfig meshConfig)
		: QObject()
{
	this->w = w;
	this->h = h;
	this->l = l;
	this->limitMin = limitMin;
	this->limitMax = limitMax;
	this->outputFileName = outputFileName;
	this->maxIter = maxIter;
	this->meshConfig = meshConfig;
	stop = false;
}

cMeshExport::~cMeshExport() = default;

void cMeshExport::slotUpdateProgressAndStatus(int i, quint64 polygonsCount)
{
	QString statusText =
		" - " + tr("Processing layer %1 of %2. Got %3 polygons").arg(i + 1).arg(w).arg(polygonsCount);

	double percentDone = double(i) / w;

	emit signalUpdateProgressAndStatus(
		tr("Mesh Export") + statusText, progressText.getText(percentDone), percentDone);
}

void cMeshExport::ProcessVolume()
{
	std::shared_ptr<sRenderData> renderData(new sRenderData);

	cObjectsTree objectsTree;
	objectsTree.CreateNodeDataFromParameters(gPar);
	renderData->nodesDataForRendering = objectsTree.GetNodeDataListForRendering();

	std::shared_ptr<cHybridFractalSequences> fractals(new cHybridFractalSequences());
	fractals->CreateSequences(gPar, gParFractal, renderData->nodesDataForRendering);
	std::shared_ptr<sParamRender> params(new sParamRender(
		gPar, &renderData->objectData, &renderData->nodesDataForRendering, gParFractal));

	CreateMaterialsVector(gPar, &renderData.get()->materials, false, true, false);

	if (params->objectsTreeEnable)
	{
		cHybridFractalSequences hybridSequences;
		hybridSequences.CreateSequences(gPar, gParFractal, renderData->nodesDataForRendering);
		renderData->hybridFractalSequences = hybridSequences;
	}

	renderData->ValidateObjects();

	params->N = maxIter;

	// calculate uniform mesh step
	double sizeX = (limitMax.x - limitMin.x);
	double sizeY = (limitMax.y - limitMin.y);
	double sizeZ = (limitMax.z - limitMin.z);
	double maxSize = dMax(sizeX, sizeY, sizeZ);
	double step = maxSize / w;

	double dist_thresh;
	if (!params->constantDEThreshold)
		dist_thresh = 0.5 * step / params->detailLevel;
	else
		dist_thresh = params->DEThresh;

	// extension by one at each side
	double extension = step + dist_thresh;
	limitMax += CVector3(extension, extension, extension);
	limitMin -= CVector3(extension, extension, extension);

	w = int(sizeX / step);
	h = int(sizeY / step);
	l = int(sizeZ / step);

	limitMax.x = limitMin.x + w * step;
	limitMax.y = limitMin.y + h * step;
	limitMax.z = limitMin.z + l * step;

	// update fractal limits to calculated box
	params.get()->limitMin = limitMin + CVector3(extension, extension, extension);
	params.get()->limitMax = limitMax - CVector3(extension, extension, extension);

	progressText.ResetTimer();

	std::vector<double> vertices;
	std::vector<long long> polygons;
	std::vector<double> colorIndices;

	WriteLog("Starting marching cubes...", 2);
	MarchingCubes *marchingCube;
	try
	{
		marchingCube = new MarchingCubes(gPar, gParFractal, params, fractals, renderData, w, h, l,
			limitMin, limitMax, dist_thresh, &stop, vertices, polygons, colorIndices);
	}
	catch (std::bad_alloc &ba)
	{
		QString errorMessage = QString("bad_alloc caught in MarchingCubes: ") + ba.what()
													 + ", maybe required mesh dimension to big?";
		qCritical() << errorMessage;
		emit signalUpdateProgressAndStatus(errorMessage, "Error occured", 0.0);
		emit finished();
		return;
	}

	QThread *thread = new QThread();
	thread->setObjectName("MarchingCubes"); // name thread for debugging
	marchingCube->moveToThread(thread);
	QObject::connect(marchingCube, &MarchingCubes::signalUpdateProgressAndStatus, this,
		&cMeshExport::slotUpdateProgressAndStatus);
	connect(thread, SIGNAL(started()), marchingCube, SLOT(RunMarchingCube()));
	connect(marchingCube, SIGNAL(finished()), thread, SLOT(quit()));
	connect(thread, SIGNAL(finished()), marchingCube, SLOT(deleteLater()));
	connect(thread, SIGNAL(finished()), thread, SLOT(deleteLater()));
	thread->start();
	while (!thread->isFinished())
	{
		gApplication->processEvents();
		Wait(100); // wait till finished
	}

	if (stop)
	{
		// the mesh is not complete, so an existing file must not be replaced by it
		emit signalUpdateProgressAndStatus(
			tr("Mesh Export stopped - the mesh is not complete and was not saved"),
			progressText.getText(1.0), 1.0);
		emit finished();
		return;
	}

	WriteLog("Marching cubes done.", 2);

	std::vector<sRGB8> colorsRGB;
	cColorGradient gradient;
	gradient.SetColorsFromString(gPar->Get<QString>("mat1_surface_color_gradient"));
	double colorSpeed = gPar->Get<double>("mat1_coloring_speed");
	double colorOffset = gPar->Get<double>("mat1_coloring_palette_offset");

	for (double colorIndice : colorIndices)
	{
		double nrCol = fmod(fabs(colorIndice), 248.0 * 256.0); // kept for compatibility
		double colorPosition = fmod(nrCol / 256.0 / 10.0 * colorSpeed + colorOffset, 1.0);
		sRGB color = gradient.GetColor(colorPosition, false);
		sRGB8 color8(uchar(color.R), uchar(color.G), uchar(color.B));
		colorsRGB.push_back(color8);
	}

	// Save to file
	MeshFileSave::structSaveMeshData meshData(&vertices, &polygons, &colorsRGB);
	MeshFileSave *meshFileSave = MeshFileSave::create(outputFileName, meshConfig, meshData);
	QObject::connect(meshFileSave, &MeshFileSave::updateProgressAndStatus, this,
		&cMeshExport::signalUpdateProgressAndStatus);
	completed = meshFileSave->SaveMesh();

	QString statusText;
	if (!completed)
		statusText = tr("Mesh Export - Failed to write output file!");
	else
		statusText = tr("Mesh Export finished - Processed %1 layers and got %2 polygons")
									 .arg(w)
									 .arg(polygons.size() / 3);
	emit signalUpdateProgressAndStatus(statusText, progressText.getText(1.0), 1.0);
	emit finished();
}
