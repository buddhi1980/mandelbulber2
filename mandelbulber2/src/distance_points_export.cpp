/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * distance points export - see the header for the description
 */

#include "distance_points_export.hpp"

#include <map>

#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include "animation_frames.hpp"
#include "calculate_distance.hpp"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "keyframes.hpp"
#include "objects_tree.h"
#include "parameters.hpp"
#include "progress_text.hpp"
#include "render_data.hpp"
#include "scripts.h"
#include "system_data.hpp"
#include "write_log.hpp"

// needed for per-thread traversal stack buffer indexing in the
// OpenMP-parallel point querying loop
#ifdef _OPENMP
#include <omp.h>
#endif

cDistancePointsExport::cDistancePointsExport(const QString &inputFile, const QString &outputFile,
	enumDistanceMode mode, std::shared_ptr<cKeyframes> keyframes,
	std::shared_ptr<cAnimationFrames> animFrames, QObject *parent)
		: QObject(parent),
			inputFile(inputFile),
			outputFile(outputFile),
			mode(mode),
			keyframes(keyframes),
			animFrames(animFrames)
{
}

QString cDistancePointsExport::formatNumber(double value, const QLocale &locale)
{
	// 'g' with 15 significant digits, like the camera path export, but through the
	// locale so that the decimal separator matches the system settings
	return locale.toString(value, 'g', 15);
}

bool cDistancePointsExport::ParseInputCsv(const QString &fileName, const QLocale &locale,
	std::vector<sDistanceQueryRow> *rows, QStringList *warnings, QString *errorMessage)
{
	QFile file(fileName);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		if (errorMessage)
			*errorMessage = QObject::tr("Cannot open the points file: %1").arg(file.errorString());
		return false;
	}

	const QString all = QString::fromUtf8(file.readAll());
	file.close();

	bool headerChecked = false;
	int lineNumber = 0;
	for (const QString &rawLine : all.split('\n'))
	{
		++lineNumber;
		const QString line = rawLine.trimmed();
		if (line.isEmpty() || line.startsWith('#')) continue;

		QStringList fields;
		for (const QString &field : line.split(';'))
			fields.append(field.trimmed());

		// the first data line decides whether the file starts with a header; it is a
		// header when its first three fields are not numbers in the system locale
		if (!headerChecked)
		{
			headerChecked = true;
			bool isHeader = false;
			if (fields.size() < 3)
			{
				isHeader = true;
			}
			else
			{
				bool okX = false;
				bool okY = false;
				locale.toDouble(fields[0], &okX);
				locale.toDouble(fields[1], &okY);
				isHeader = !okX || !okY;
			}
			if (isHeader)
			{
				if (warnings)
					warnings->append(
						QObject::tr("line %1: header detected, columns are: %2").arg(lineNumber).arg(line));
				continue;
			}
		}

		sDistanceQueryRow row;
		row.rawFields = fields;

		if (fields.size() < 3 || fields.size() > 4)
		{
			row.valid = false;
			if (warnings)
				warnings->append(
					QObject::tr("line %1: expected 3 or 4 columns, got %2; the row will "
											"be echoed with empty results")
						.arg(lineNumber)
						.arg(fields.size()));
			rows->push_back(row);
			continue;
		}

		bool okX = false;
		bool okY = false;
		bool okZ = false;
		const double x = locale.toDouble(fields[0], &okX);
		const double y = locale.toDouble(fields[1], &okY);
		const double z = locale.toDouble(fields[2], &okZ);
		if (!okX || !okY || !okZ)
		{
			row.valid = false;
			if (warnings)
				warnings->append(
					QObject::tr("line %1: cannot parse the point coordinates; the row "
											"will be echoed with empty results")
						.arg(lineNumber));
			rows->push_back(row);
			continue;
		}
		row.point = CVector3(x, y, z);
		row.valid = true;

		if (fields.size() == 4)
		{
			bool okFrame = false;
			const int frame = locale.toInt(fields[3], &okFrame);
			if (!okFrame)
			{
				row.valid = false;
				if (warnings)
					warnings->append(
						QObject::tr("line %1: cannot parse the frame number; the row "
												"will be echoed with empty results")
							.arg(lineNumber));
				rows->push_back(row);
				continue;
			}
			row.frame = frame;
			row.hasFrame = true;
		}

		rows->push_back(row);
	}

	if (rows->empty())
	{
		if (errorMessage)
			*errorMessage = QObject::tr("The points file contains no data rows: %1").arg(fileName);
		return false;
	}
	return true;
}

bool cDistancePointsExport::applyAnimationFrame(int frame, std::shared_ptr<cParameterContainer> par,
	std::shared_ptr<cFractalContainer> fractalPar, QString *errorMessage) const
{
	switch (mode)
	{
		case enumDistanceMode::keyframeMode:
		{
			const int totalFrames = keyframes->GetTotalNumberOfFrames();
			if (frame < 0 || frame >= totalFrames)
			{
				if (errorMessage)
					*errorMessage = QObject::tr(
						"frame %1 is out of range; the keyframe animation "
						"has %2 frames (valid: 0 - %3)")
														.arg(frame)
														.arg(totalFrames)
														.arg(totalFrames - 1);
				return false;
			}
			// the same steps as in cKeyframeAnimation::RenderKeyframes()
			par->Set("frame_no", frame);
			keyframes->GetInterpolatedFrameAndConsolidate(frame, par, fractalPar);
			break;
		}
		case enumDistanceMode::flightMode:
		{
			const int totalFrames = animFrames->GetNumberOfFrames();
			if (frame < 0 || frame >= totalFrames)
			{
				if (errorMessage)
					*errorMessage = QObject::tr(
						"frame %1 is out of range; the flight animation "
						"has %2 frames (valid: 0 - %3)")
														.arg(frame)
														.arg(totalFrames)
														.arg(totalFrames - 1);
				return false;
			}
			// the same steps as in cFlightAnimation::RenderFrame()
			animFrames->GetFrameAndConsolidate(frame, par, fractalPar);
			par->Set("frame_no", frame);
			break;
		}
		case enumDistanceMode::stillMode: break;
	}

	// scripts (and the "animation" evaluated parameters) are applied by the render
	// job for every frame, so do the same here (see cInterface::StartRender())
	cScripts::EvaluateAll(par, fractalPar);
	return true;
}

bool cDistancePointsExport::computeFrame(const std::vector<size_t> &rowIndexes,
	std::vector<sDistanceQueryRow> *rows, std::shared_ptr<cParameterContainer> par,
	std::shared_ptr<cFractalContainer> fractalPar, QString *errorMessage) const
{
	// build the render scene exactly like the voxel/mesh export does, so the DE
	// queries use the same objects tree and fractal sequences as the renderer
	std::shared_ptr<sRenderData> renderData(new sRenderData);

	cObjectsTree objectsTree;
	objectsTree.CreateNodeDataFromParameters(par);
	renderData->nodesDataForRendering = objectsTree.GetNodeDataListForRendering();

	std::shared_ptr<cHybridFractalSequences> fractals(new cHybridFractalSequences());
	fractals->CreateSequences(par, fractalPar, renderData->nodesDataForRendering);

	std::shared_ptr<sParamRender> params(
		new sParamRender(par, &renderData->objectData, &renderData->nodesDataForRendering, fractalPar));

	renderData->hybridFractalSequences = *fractals;
	renderData->ValidateObjects();

	// Per-thread object-tree traversal stack buffers, allocated once before the
	// OpenMP-parallel query loop so that no dynamic allocation happens inside
	// CalculateDistance.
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

	if (rowIndexes.empty()) return true;
	(void)errorMessage;

#pragma omp parallel for schedule( \
		dynamic, 1) // long long is used because size_t doesn't work with msvc and OpenMP
	for (long long i = 0; i < static_cast<long long>(rowIndexes.size()); i++)
	{
		sDistanceQueryRow &row = (*rows)[rowIndexes[i]];

		// the distance threshold mirrors cRenderWorker::CalcDistThresh() for the
		// scene camera: it is the tolerance with which the ray marcher would call
		// this point a surface hit
		double distThresh;
		if (params->iterThreshMode)
			distThresh = (params->camera - row.point).Length() * params->resolution * params->fov;
		else if (params->constantDEThreshold)
			distThresh = params->DEThresh;
		else
			distThresh = (params->camera - row.point).Length() * params->resolution * params->fov
									 / params->detailLevel;

		if (params->perspectiveType == params::perspEquirectangular) distThresh *= 0.5;

		if (params->advancedQuality)
		{
			if (distThresh > params->detailSizeMax) distThresh = params->detailSizeMax;
			if (distThresh < params->detailSizeMin) distThresh = params->detailSizeMin;
		}

		// a point placed exactly in the camera would give a zero threshold, which
		// would also disable the smooth-combination cutoffs; fall back to DE_thresh
		if (!(distThresh > 0.0)) distThresh = params->DEThresh;

		sDistanceOut distanceOut;
		const sDistanceIn distanceIn(row.point, distThresh, false);

#ifdef _OPENMP
		const int threadNum = omp_get_thread_num();
#else
		const int threadNum = 0;
#endif
		const double dist = CalculateDistance(
			*params, *fractals, distanceIn, &distanceOut, renderData.get(), &objectStacks[threadNum]);

		row.distance = dist;
		row.iters = distanceOut.iters;
		row.objectId = distanceOut.objectId;
		row.inside = dist <= distThresh;
	}
	return true;
}

bool cDistancePointsExport::Process(QString *errorMessage)
{
	const QLocale locale = QLocale::system();

	std::vector<sDistanceQueryRow> rows;
	QStringList warnings;
	if (!ParseInputCsv(inputFile, locale, &rows, &warnings, errorMessage)) return false;

	QTextStream out(stdout);
	for (const QString &warning : warnings)
		out << QObject::tr("Warning: %1").arg(warning) << "\n";

	// in still mode the frame column is meaningless; warn once and query everything
	// against the scene as loaded (frame 0 of the grouping)
	bool frameColumnUsed = false;
	for (sDistanceQueryRow &row : rows)
	{
		if (mode == enumDistanceMode::stillMode) row.frame = 0;
		if (row.valid && row.hasFrame) frameColumnUsed = true;
		if (row.valid && row.frame < 0)
		{
			if (errorMessage)
				*errorMessage = QObject::tr("negative frame number %1 in the points file").arg(row.frame);
			return false;
		}
	}
	if (mode == enumDistanceMode::stillMode && frameColumnUsed)
		out << QObject::tr("Warning: still mode ignores the frame column; using the scene as loaded")
				<< "\n";

	// group the rows by frame, ascending; the scene is rebuilt only once per frame
	std::map<int, std::vector<size_t>> rowsByFrame;
	bool anyValid = false;
	for (size_t i = 0; i < rows.size(); i++)
	{
		if (!rows[i].valid) continue;
		anyValid = true;
		rowsByFrame[rows[i].frame].push_back(i);
	}
	if (!anyValid)
	{
		if (errorMessage) *errorMessage = QObject::tr("No valid point rows found in %1").arg(inputFile);
		return false;
	}

	// clone the containers so the global scene state is not modified by the frame
	// interpolation (same approach as CalculateCameraPath())
	auto par = std::make_shared<cParameterContainer>();
	*par = *gPar;
	auto fractalPar = std::make_shared<cFractalContainer>();
	*fractalPar = *gParFractal;

	if (mode == enumDistanceMode::keyframeMode)
	{
		keyframes->UpdateFramesIndexesTable();
		keyframes->ClearMorphCache();
		// the sound-driven parameters (AnimBySound) are modulated inside
		// InterpolateSingleParameter, but only after the audio curves are computed;
		// do the same preparation as cKeyframeAnimation::RenderKeyframes() before
		// its frame loop, otherwise getAnimation() returns 0 everywhere
		keyframes->RefreshAllAudioTracks(par);
	}

	cProgressText progressText;
	progressText.ResetTimer();
	const size_t totalPoints = rows.size();
	size_t processedPoints = 0;

	for (const auto &entry : rowsByFrame)
	{
		const int frame = mode == enumDistanceMode::stillMode ? 0 : entry.first;

		QString frameError;
		if (!applyAnimationFrame(frame, par, fractalPar, &frameError))
		{
			if (errorMessage) *errorMessage = frameError;
			return false;
		}

		if (!computeFrame(entry.second, &rows, par, fractalPar, errorMessage)) return false;

		processedPoints += entry.second.size();
		const double percentDone = double(processedPoints) / double(totalPoints);
		const QString statusText =
			" - " + QObject::tr("Processing frame %1 (%2 points)").arg(frame).arg(entry.second.size());
		emit updateProgressAndStatus(QObject::tr("Distance Points Export") + statusText,
			progressText.getText(percentDone), percentDone);
	}

	// write the result CSV: input fields echoed first, then the computed columns;
	// invalid rows keep their place with empty result fields
	QFile file(outputFile);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
	{
		if (errorMessage)
			*errorMessage = QObject::tr("Cannot write the output file: %1").arg(file.errorString());
		return false;
	}

	QTextStream csv(&file);
	const QString modeText = mode == enumDistanceMode::keyframeMode ? "keyframe"
													 : mode == enumDistanceMode::flightMode ? "flight"
																																	: "still";
	csv << "# Mandelbulber distance points export\n";
	csv << "# scene: " << systemData.lastSettingsFile << " mode: " << modeText << "\n";
	csv << "# distance: estimated distance to the surface (raw DE value, double precision)\n";
	csv << "# inside: 1 when distance <= the renderer surface threshold for that point\n";
	csv << "x;y;z;frame;distance;iters;object_id;inside\n";

	for (const sDistanceQueryRow &row : rows)
	{
		// echo the input columns (x, y, z, frame) exactly as given, padded to 4
		for (int col = 0; col < 4; col++)
		{
			if (col > 0) csv << ";";
			if (col < row.rawFields.size()) csv << row.rawFields[col];
		}
		if (row.valid)
		{
			csv << ";" << formatNumber(row.distance, locale) << ";" << locale.toString(row.iters) << ";"
					<< locale.toString(row.objectId) << ";" << (row.inside ? 1 : 0);
		}
		else
		{
			csv << ";;;;";
		}
		csv << "\n";
	}

	csv.flush();
	file.close();
	if (file.error() != QFileDevice::NoError)
	{
		if (errorMessage) *errorMessage = file.errorString();
		return false;
	}

	WriteLogString("DistancePointsExport: wrote results to", outputFile, 2);
	emit updateProgressAndStatus(
		QObject::tr("Distance Points Export finished"), progressText.getText(1.0), 1.0);
	emit finished();
	return true;
}
