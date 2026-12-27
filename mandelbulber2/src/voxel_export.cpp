/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-20 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Sebastian Jennen (jenzebas@gmail.com)
 *
 * cVoxelExport calculates voxel volume and stores data in image layers for 3d reconstruction
 *
 * This class calculates the volume in between the limitMin and limitMax points
 * with a resolution of w * h * l. for each voxel ProcessVolume() determines if the point
 * is inside the fractal, or not. The result is saved in layers of X-Y planes in StoreLayer
 * to the output folder as a black-and-white PNG file.
 */

#include "voxel_export.hpp"

#include <memory>

#include <QFileInfo>
#include <QThread>
#include <QVector>

#include "calculate_distance.hpp"
#include "common_math.h"
#include "file_image.hpp"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "initparameters.hpp"
#include "object_data.hpp"
#include "opencl_engine_render_fractal.h"
#include "opencl_global.h"
#include "progress_text.hpp"
#include "render_data.hpp"
#include "system.hpp"
#include "system_data.hpp"
#include "write_log.hpp"

// needed for per-thread traversal stack buffer indexing in the
// OpenMP-parallel voxelizing loop
#ifdef _OPENMP
#include <omp.h>
#endif

cVoxelExport::cVoxelExport(int w, int h, int l, CVector3 limitMin, CVector3 limitMax, QDir folder,
	int maxIter, bool greyscale)
		: QObject()
{
	this->w = w;
	this->h = h;
	this->l = l;
	this->limitMin = limitMin;
	this->limitMax = limitMax;
	this->folder = folder;
	this->maxIter = maxIter;
	this->greyscale = greyscale;
	voxelLayer.resize(w * h);
	stop = false;
}

cVoxelExport::~cVoxelExport()
{
	// nothing to delete
}

void cVoxelExport::ProcessVolume()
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

	const double stepX = (limitMax.x - limitMin.x) * (1.0 / w);
	const double stepY = (limitMax.y - limitMin.y) * (1.0 / h);
	const double stepZ = (limitMax.z - limitMin.z) * (1.0 / l);

	double dist_thresh;
	if (!params->constantDEThreshold)
		dist_thresh = 0.5 * dMin(stepX, stepY, stepZ) / params->detailLevel;
	else
		dist_thresh = params->DEThresh;

	cProgressText progressText;
	progressText.ResetTimer();

	bool openClEnabled = false;
	std::vector<double> voxelDistances;
	std::vector<int> voxelIterations;

#ifdef USE_OPENCL
	openClEnabled =
		gPar->Get<bool>("opencl_enabled")
		&& cOpenClEngineRenderFractal::enumClRenderEngineMode(gPar->Get<int>("opencl_mode"))
				 != cOpenClEngineRenderFractal::clRenderEngineTypeNone;

	sClMeshExport clMeshParams;
	clMeshParams.distThresh = dist_thresh;
	clMeshParams.limitMax = toClFloat3(limitMax);
	clMeshParams.limitMin = toClFloat3(limitMin);
	clMeshParams.maxiter = params->N;
	clMeshParams.size = toClInt3(w, h, l);
	clMeshParams.sliceHeight = h;
	clMeshParams.sliceWidth = w;
	clMeshParams.coloredMesh = false;
	clMeshParams.slicesAlongZ = true;

	if (openClEnabled)
	{
		cObjectsTree objectsTreeOCL;
		objectsTreeOCL.CreateNodeDataFromParameters(gPar);
		std::vector<cObjectsTree::sNodeDataForRendering> nodesOCL =
			objectsTreeOCL.GetNodeDataListForRendering();
		std::shared_ptr<cHybridFractalSequences> hybridFractals(new cHybridFractalSequences());
		hybridFractals->CreateSequences(gPar, gParFractal, nodesOCL);

		gOpenCl->openClEngineRenderFractal->Lock();
		gOpenCl->openClEngineRenderFractal->SetParameters(
			gPar, gParFractal, params, hybridFractals, renderData, true);
		gOpenCl->openClEngineRenderFractal->SetMeshExportParameters(&clMeshParams);
		if (gOpenCl->openClEngineRenderFractal->LoadSourcesAndCompile(gPar))
		{
			gOpenCl->openClEngineRenderFractal->CreateKernel4Program(gPar);
			WriteLogDouble("OpenCl render fractal - needed mem:",
				gOpenCl->openClEngineRenderFractal->CalcNeededMemory() / 1048576.0, 2);
			gOpenCl->openClEngineRenderFractal->PreAllocateBuffers(gPar);
			gOpenCl->openClEngineRenderFractal->CreateCommandQueue();
		}
		else
		{
			emit finished();
			gOpenCl->openClEngineRenderFractal->ReleaseMemory();
			gOpenCl->openClEngineRenderFractal->Unlock();
			return;
		}

		voxelDistances.resize(w * h);
		voxelIterations.resize(w * h);
	}

#endif // USE_OPENCL

	bool layerFailed = !PrepareFolder();
	for (long long z = 0; z < l && !layerFailed; z++)
	{
		const QString statusText =
			" - " + tr("Processing layer %1 of %2").arg(QString::number(z + 1), QString::number(l));
		const double percentDone = double(z) / l;
		emit updateProgressAndStatus(
			tr("Voxel Export") + statusText, progressText.getText(percentDone), percentDone);

#ifdef USE_OPENCL
		if (openClEnabled)
		{
			bool result = gOpenCl->openClEngineRenderFractal->Render(&voxelDistances, nullptr,
				&voxelIterations, z, renderData->stopRequest, renderData.get(), 0);

			if (!result)
			{
				gOpenCl->openClEngineRenderFractal->ReleaseMemory();
				gOpenCl->openClEngineRenderFractal->Unlock();
				emit finished(); // the dialog waits for this signal
				return;
			}

			for (long long x = 0; x < w; x++)
			{
				for (long long y = 0; y < h; y++)
				{
					long long address = x + y * w;
					if (greyscale)
					{
						voxelLayer[address] =
							static_cast<unsigned char>((voxelIterations[address] - 1) * 255 / maxIter);
					}
					else
					{
						voxelLayer[address] =
							static_cast<unsigned char>(voxelDistances[address] <= dist_thresh);
					}
				}
			}
		}

#endif // USE_OPENCL

		if (!openClEnabled)
		{
			// Per-thread object-tree traversal stack buffers, allocated once
			// before the OpenMP-parallel voxelizing loop so that no dynamic
			// allocation happens inside CalculateDistance.
#ifdef _OPENMP
			const int nThreads = omp_get_max_threads();
#else
			const int nThreads = 1;
#endif
			const int depth = GetObjectTreeRequiredStackDepth(renderData->nodesDataForRendering);
			std::vector<std::vector<ObjectTreeStackFrame>> objectStacks(nThreads);
			for (auto &stack : objectStacks)
			{
				stack.resize(depth);
			}

#pragma omp parallel for schedule( \
		dynamic, 1) // long long is used because size_t doesn't work with msvc and OpenMP
			for (long long x = 0; x < w; x++)
			{
				CVector3 point;
				for (long long y = 0; y < h; y++)
				{
					if (stop) break;
					point.x = limitMin.x + x * stepX;
					point.y = limitMin.y + y * stepY;
					point.z = limitMin.z + z * stepZ;

					sDistanceOut distanceOut;
					const sDistanceIn distanceIn(point, dist_thresh, false);

					// index into the per-thread traversal stack (0 in serial builds)
#ifdef _OPENMP
					const int threadNum = omp_get_thread_num();
#else
					const int threadNum = 0;
#endif
					const double dist = CalculateDistance(*params, *fractals, distanceIn, &distanceOut,
						renderData.get(), &objectStacks[threadNum]);

					if (greyscale)
					{
						voxelLayer[x + y * w] =
							static_cast<unsigned char>((distanceOut.iters - 1) * 255 / maxIter);
					}
					else
					{
						voxelLayer[x + y * w] = static_cast<unsigned char>(dist <= dist_thresh);
					}
				} // for y
			} // for x
		} // if not openClEnabled

		if (systemData.globalStopRequest) stop = true; // the set of slices is not complete
		if (stop) break;
		layerFailed = !StoreLayer(z);
	}

#ifdef USE_OPENCL
	if (openClEnabled)
	{
		gOpenCl->openClEngineRenderFractal->ReleaseMemory();
		gOpenCl->openClEngineRenderFractal->Unlock();
	}
#endif // USE_OPENCL

	if (!stop && !layerFailed) layerFailed = !MoveLayersFromTemporaryFolder();
	completed = !stop && !layerFailed;

	QString statusText;
	if (stop)
		statusText = tr("Voxel Export finished - Cancelled export");
	else if (layerFailed)
		statusText = tr("Voxel Export - Failed to write output file!");
	else
		statusText = tr("Voxel Export finished - Processed %1 layers").arg(QString::number(l));
	emit updateProgressAndStatus(statusText, progressText.getText(1.0), 1.0);
	emit finished();
}

QStringList cVoxelExport::FindLayers(const QDir &folder)
{
	return folder.entryList({"layer_?????.png"}, QDir::Files, QDir::Name);
}

bool cVoxelExport::IsComplete(const QDir &folder, int numberOfLayers)
{
	const QStringList layers = FindLayers(folder);
	if (numberOfLayers < 1 || layers.size() != numberOfLayers) return false;
	for (int i = 0; i < numberOfLayers; i++)
	{
		if (layers[i] != QString("layer_%1.png").arg(i, 5, 10, QChar('0'))
				|| QFileInfo(folder.filePath(layers[i])).size() == 0)
			return false;
	}
	return true;
}

// Older slices stay untouched until all new ones are ready, because a stopped export would leave a
// mixture of two different volumes in the folder
bool cVoxelExport::PrepareFolder()
{
	finalFolder = folder;

	// a folder which can't be read looks like an empty one, but it doesn't even have "." and ".."
	if (!folder.isRoot()
			&& folder.entryList(QDir::AllEntries | QDir::Hidden | QDir::System).isEmpty())
	{
		ShowMessage(
			tr("Cannot read the folder %1").arg(QDir::toNativeSeparators(folder.absolutePath())),
			cErrorMessage::errorMessage);
		return false;
	}

	if (!onlyCompleteSet && FindLayers(folder).isEmpty()) return true;
	temporaryFolder.reset(new QTemporaryDir(folder.absoluteFilePath("unfinished_XXXXXX")));
	if (!temporaryFolder->isValid())
	{
		ShowMessage(
			tr("Cannot create a folder in %1").arg(QDir::toNativeSeparators(folder.absolutePath())),
			cErrorMessage::errorMessage);
		return false;
	}
	folder = QDir(temporaryFolder->path());
	return true;
}

// Either all slices are replaced or none of them. Finished slices, old and new ones, are never
// deleted before the new set is complete at its place.
bool cVoxelExport::MoveLayersFromTemporaryFolder()
{
	if (!temporaryFolder) return true;
	temporaryFolder->setAutoRemove(false);

	const QStringList newLayers = FindLayers(folder);
	const QStringList oldLayers = FindLayers(finalFolder);

	QTemporaryDir backupFolder(finalFolder.absoluteFilePath("replaced_XXXXXX"));
	backupFolder.setAutoRemove(false);
	const QDir backup(backupFolder.path());

	// returns the names of the files which were moved, it stops at the first error
	const auto moveFiles = [](const QStringList &names, const QDir &from, const QDir &to)
	{
		QStringList moved;
		for (const QString &name : names)
		{
			if (!QFile::rename(from.absoluteFilePath(name), to.absoluteFilePath(name))) break;
			moved.append(name);
		}
		return moved;
	};

	QStringList movedOld, movedNew;
	if (backupFolder.isValid()) movedOld = moveFiles(oldLayers, finalFolder, backup);
	const bool oldMoved = backupFolder.isValid() && movedOld.size() == oldLayers.size();
	if (oldMoved) movedNew = moveFiles(newLayers, folder, finalFolder);

	if (!oldMoved || movedNew.size() != newLayers.size())
	{
		const bool newBack = moveFiles(movedNew, finalFolder, folder).size() == movedNew.size();
		const bool oldBack = moveFiles(movedOld, backup, finalFolder).size() == movedOld.size();
		QString text = tr("Cannot replace the slices in %1. The new slices are in the folder %2")
										 .arg(QDir::toNativeSeparators(finalFolder.absolutePath()),
											 QDir::toNativeSeparators(folder.absolutePath()));
		if (newBack && oldBack)
			backupFolder.remove();
		else
			text += "\n"
							+ tr("The old slices are in the folder %1")
									.arg(QDir::toNativeSeparators(backup.absolutePath()));
		ShowMessage(text, cErrorMessage::errorMessage);
		return false;
	}
	temporaryFolder->remove();

	// The new set can have fewer slices. The other old ones are kept, but not in the same folder,
	// where they would look like a part of the new volume.
	for (const QString &name : newLayers)
		QFile::remove(backup.absoluteFilePath(name));
	const int numberOfOtherLayers = FindLayers(backup).size();
	if (numberOfOtherLayers == 0)
		backupFolder.remove();
	else
		ShowMessage(
			tr("The folder had %1 more slices of an older volume. They are now in the folder %2")
				.arg(QString::number(numberOfOtherLayers), QDir::toNativeSeparators(backup.absolutePath())),
			cErrorMessage::warningMessage);
	return true;
}

// the export runs in its own thread when it is started from the window
void cVoxelExport::ShowMessage(const QString &text, cErrorMessage::enumMessageType type) const
{
	if (QThread::currentThread() == gErrorMessage->thread())
		cErrorMessage::showMessage(text, type);
	else
		gErrorMessage->showMessageFromOtherThread(text, type);
}

bool cVoxelExport::StoreLayer(int z) const
{
	const QString filename =
		folder.absolutePath() + QDir::separator() + QString("layer_%1.png").arg(z, 5, 10, QChar('0'));
	const bool saved =
		greyscale ? ImageFileSavePNG::SavePNGQtGreyscale(filename, voxelLayer.data(), w, h)
							: ImageFileSavePNG::SavePNGQtBlackAndWhite(filename, voxelLayer.data(), w, h);
	if (!saved)
	{
		ShowMessage(
			QObject::tr("Can't save image to PNG file!\n") + filename, cErrorMessage::errorMessage);
	}
	return saved;
}
