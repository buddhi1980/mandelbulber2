/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2017-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com), Robert Pancoast (RobertPancoast77@gmail.com),
 *  Sebastian Jennen (jenzebas@gmail.com)
 *
 * cOpenClEngineRenderFractal - prepares and executes fractal rendering on opencl
 */

#include "opencl_engine_render_fractal.h"

#include <functional>
#include <map>
#include <memory>

#include <QtAlgorithms>
#include <QtConcurrent>

#include "camera_target.hpp"
#include "calculate_distance.hpp"
#include "cimage.hpp"
#include "common_math.h"
#include "denoiser.h"
#include "files.h"
#include "fractal.h"
#include "object_node_type.h"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "global_data.hpp"
#include "material.h"
#include "netrender.hpp"
#include "hybrid_fractal_sequences.h"
#include "opencl_dynamic_data.hpp"
#include "opencl_hardware.h"
#include "opencl_scheduler.h"
#include "opencl_textures_data.h"
#include "opencl_worker_output_queue.h"
#include "opencl_worker_thread.h"
#include "parameters.hpp"
#include "perlin_noise_octaves.h"
#include "progress_text.hpp"
#include "rectangle.hpp"
#include "render_data.hpp"
#include "render_worker.hpp"
#include "system_data.hpp"
#include "system_directories.hpp"
#include "texture.hpp"
#include "wait.hpp"
#include "write_log.hpp"

#include "formula/definition/all_fractal_list.hpp"
#include "formula/definition/legacy_fractal_transforms.hpp"

// custom includes
#ifdef USE_OPENCL
#include "opencl/fractal_cl.h"
#include "opencl/fractparams_cl.hpp"
#include "../opencl/mesh_export_data_cl.h"
#endif

cOpenClEngineRenderFractal::cOpenClEngineRenderFractal(cOpenClHardware *_hardware)
		: cOpenClEngine(_hardware)
{
#ifdef USE_OPENCL
	optimalJob.sizeOfPixel = sizeof(sClPixel);
	autoRefreshMode = false;
	monteCarlo = false;

	renderEngineMode = clRenderEngineTypeNone;
	meshExportMode = false;
	distanceMode = false;
	useOptionalImageChannels = false;
	reservedGpuTime = 0.0;

	hasBooleanNodes = false;
	m_isHybrid = false;

	// create empty list of custom formulas
	customFormulaCodes.clear();

	// qDebug() << "sizeof(sClPixel)" << sizeof(sClPixel);
#endif
}

cOpenClEngineRenderFractal::~cOpenClEngineRenderFractal()
{
#ifdef USE_OPENCL
	ReleaseMemory();
#endif
}

#ifdef USE_OPENCL

void cOpenClEngineRenderFractal::ReleaseMemory()
{
	constantInBuffer.reset();
	inCLConstBuffer.clear();
	constantInMeshExportBuffer.reset();
	inCLConstMeshExportBuffer.clear();
	inCLBuffer.clear();
	inCLTextureBuffer.clear();
	backgroundImage2D.clear();
	backgroundImageBuffer.clear();
	dynamicData.reset();
	texturesData.reset();
	inBuffer.clear();
	inTextureBuffer.clear();
	perlinNoiseSeeds.clear();
	inCLPerlinNoiseSeedsBuffer.clear();

	cOpenClEngine::ReleaseMemory();
	distanceMode = false;
}

// name of main kernel function used by build function
QString cOpenClEngineRenderFractal::GetKernelName()
{
	return QString("fractal3D");
}

// create list of header files to be included in opencl program
void cOpenClEngineRenderFractal::CreateListOfHeaderFiles(QStringList &clHeaderFiles)
{
	clHeaderFiles.append("defines_cl.h");
	clHeaderFiles.append("opencl_typedefs.h");
	clHeaderFiles.append("opencl_algebra.h");
	clHeaderFiles.append("common_params_cl.hpp");
	clHeaderFiles.append("image_adjustments_cl.h");
	clHeaderFiles.append("fractal_cl.h");
	clHeaderFiles.append("fractal_coloring_cl.hpp");
	clHeaderFiles.append("fractparams_cl.hpp");
	clHeaderFiles.append("fractal_sequence_cl.h");
	clHeaderFiles.append("hybrid_sequence_cl.h");
	clHeaderFiles.append("texture_enums_cl.h");
	clHeaderFiles.append("material_cl.h");
	clHeaderFiles.append("shader_input_data_cl.h");
	clHeaderFiles.append("object_type_cl.h");
	clHeaderFiles.append("object_data_cl.h");
	clHeaderFiles.append("node_data_cl.h");
	clHeaderFiles.append("primitives_cl.h");
	clHeaderFiles.append("input_data_structures.h");
	clHeaderFiles.append("light_cl.h");
	clHeaderFiles.append("render_data_cl.h");
}

void cOpenClEngineRenderFractal::CreateListOfIncludes(const QStringList &clHeaderFiles,
	const QString &openclPathSlash, std::shared_ptr<const cParameterContainer> params,
	const QString &openclEnginePath, QByteArray &programEngine, const QByteArray &formulaSwitchCode)
{
	// common headers
	for (int i = 0; i < clHeaderFiles.size(); i++)
	{
		programEngine.append(
			StripNonAscii(LoadUtf8TextFromFile(openclPathSlash + clHeaderFiles.at(i))));
		programEngine.append("\n");
	}
	if (params->Get<bool>("box_folding") || params->Get<bool>("spherical_folding"))
	{
		programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "basic_foldings.cl"));
		programEngine.append("\n");
	}
	// fractal formulas - only actually used
	for (int i = 0; i < listOfUsedFormulas.size(); i++)
	{
		QString formulaName = listOfUsedFormulas.at(i);
		if (formulaName != "" && formulaName != "none")
		{
			if (formulaName.startsWith("custom"))
			{
				programEngine.append(LoadUtf8TextFromFile(
					systemDirectories.GetOpenCLTempFolder() + QDir::separator() + formulaName + ".cl"));
				programEngine.append("\n");
			}
			else
			{
				programEngine.append(
					LoadUtf8TextFromFile(systemDirectories.sharedDir + "formula" + QDir::separator()
															 + "opencl" + QDir::separator() + formulaName + ".cl"));
				programEngine.append("\n");
			}
		}
	}
	if (renderEngineMode != clRenderEngineTypeFast)
	{
		// fractal coloring
		programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "fractal_coloring.cl"));
		programEngine.append("\n");
	}
	if (params->Get<bool>("fake_lights_enabled"))
	{
		// fake lights based on orbit traps - shapes
		programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "orbit_trap_shape.cl"));
		programEngine.append("\n");
	}
	// compute fractal
	programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "compute_fractal.cl"));
	programEngine.append("\n");
	// insert dynamically generated formula switch code
	if (!formulaSwitchCode.isEmpty())
	{
		int placeholderPos = programEngine.indexOf("// PLACEHOLDER_FOR_FORMULA_ITER");
		if (placeholderPos >= 0)
		{
			int placeholderLen = int(strlen("// PLACEHOLDER_FOR_FORMULA_ITER"));
			programEngine.replace(placeholderPos, placeholderLen, formulaSwitchCode);
		}
	}
	if (!distanceMode)
	{
		// texture mapping
		programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "texture_mapping.cl"));
		programEngine.append("\n");
		if (renderEngineMode != clRenderEngineTypeFast)
		{
			// calculation of texture pixel address
			programEngine.append(
				LoadUtf8TextFromFile(openclEnginePath + "shader_texture_pixel_address.cl"));
			programEngine.append("\n");
			// calculation of bicubic interpolation for textures
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "bicubic_interpolation.cl"));
			programEngine.append("\n");
			// calculate displacement from textures
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "displacement_map.cl"));
			programEngine.append("\n");

			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "perlin_noise.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_surface_color.cl"));
			programEngine.append("\n");
			programEngine.append(
				LoadUtf8TextFromFile(openclEnginePath + "shader_perlin_noise_for_shaders.cl"));
			programEngine.append("\n");
		}
	}
	// compute fractal
	programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "primitives.cl"));
	programEngine.append("\n");
	// calculate distance
	programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "calculate_distance.cl"));
	programEngine.append("\n");
	if (!distanceMode)
	{
		// normal vector calculation
		programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "normal_vector.cl"));
		programEngine.append("\n");
		// 3D projections (3point, equirectagular, fisheye)
		programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "projection_3d.cl"));
		programEngine.append("\n");
		// stereoscipic rendering
		if (params->Get<bool>("stereo_enabled"))
		{
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "stereo.cl"));
			programEngine.append("\n");
		}

		if (renderEngineMode != clRenderEngineTypeFast)
		{
			// shaders
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_iter_opacity.cl"));
			programEngine.append("\n");
			programEngine.append(
				LoadUtf8TextFromFile(openclEnginePath + "shader_distance_fog_opacity.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_clouds_opacity.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_hsv2rgb.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_background.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_specular_highlight.cl"));
			programEngine.append("\n");
			programEngine.append(
				LoadUtf8TextFromFile(openclEnginePath + "shader_specular_highlight_combined.cl"));
			programEngine.append("\n");
			programEngine.append(
				LoadUtf8TextFromFile(openclEnginePath + "shader_fast_ambient_occlusion.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_ambient_occlusion.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_texture.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_aux_shadow.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_light_shading.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_aux_lights_shader.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_fake_lights.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_iridescence.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_normal_map_texture.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_roughness_texture.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_fresnel.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_env_mapping.cl"));
			programEngine.append("\n");
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_object.cl"));
			programEngine.append("\n");
			if (params->Get<bool>("MC_fog_illumination"))
			{
				programEngine.append(
					LoadUtf8TextFromFile(openclEnginePath + "shader_global_illumination.cl"));
				programEngine.append("\n");
				programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_volumetric.cl"));
				programEngine.append("\n");
			}
			else
			{
				programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "shader_volumetric.cl"));
				programEngine.append("\n");
				programEngine.append(
					LoadUtf8TextFromFile(openclEnginePath + "shader_global_illumination.cl"));
				programEngine.append("\n");
			}
		}
		if (renderEngineMode == clRenderEngineTypeFull)
		{
			// ray recursion
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "ray_recursion.cl"));
			programEngine.append("\n");
		}
		if (renderEngineMode != clRenderEngineTypeFast)
		{
			// Monte Carlo DOF
			programEngine.append(LoadUtf8TextFromFile(openclEnginePath + "monte_carlo_dof.cl"));
			programEngine.append("\n");
		}
	}
}

void cOpenClEngineRenderFractal::LoadSourceWithMainEngine(
	const QString &openclEnginePath, QByteArray &programEngine)
{
	// main engine
	QString engineFileName;
	if (meshExportMode)
	{
		engineFileName = "slicer_engine.cl";
	}
	else if (distanceMode)
	{
		engineFileName = "distance_engine.cl";
	}
	else
	{
		switch (renderEngineMode)
		{
			case clRenderEngineTypeFast: engineFileName = "fast_engine.cl"; break;
			case clRenderEngineTypeLimited: engineFileName = "limited_engine.cl"; break;
			case clRenderEngineTypeFull: engineFileName = "full_engine.cl"; break;
			case clRenderEngineTypeNone: break;
		}
	}

	// load main engine source
	QString engineFullFileName = openclEnginePath + engineFileName;
	programEngine.append(LoadUtf8TextFromFile(engineFullFileName));

	// adding hash code for custom formulas to the end of code to force recompile
	QCryptographicHash hashCryptProgram(QCryptographicHash::Md4);
	for (QString code : customFormulaCodes)
	{
		hashCryptProgram.addData(code.toUtf8());
	}
	QByteArray hashCustomPrograms = hashCryptProgram.result();
	QString hashText = QString("//%1").arg(QString(hashCustomPrograms.toHex()));
	programEngine.append(hashText.toUtf8());
}

bool cOpenClEngineRenderFractal::LoadSourcesAndCompile(
	std::shared_ptr<const cParameterContainer> params, QString *compilerErrorOutput)
{
	programsLoaded = false;
	readyForRendering = false;

	emit updateProgressAndStatus(tr("OpenCl - initializing"), tr("Compiling OpenCL programs"), 0.0);

	// prepare OpenCl program source code
	QByteArray programEngine;
	try
	{
		// prepare paths for includes
		QString openclPath = systemDirectories.sharedDir + "opencl" + QDir::separator();
		QString openclEnginePath = openclPath + "engines" + QDir::separator();

		// create list of header files
		QStringList clHeaderFiles;
		CreateListOfHeaderFiles(clHeaderFiles);

		if (meshExportMode) clHeaderFiles.append("mesh_export_data_cl.h");

		// generate dynamically formula switch code from pre-dedup list.
		// The objects tree can create more than one formula slot even without any hybrid
		// or boolean group node: several standalone fractals directly under the implicit
		// World root each own a single-formula sequence. The iteration loop must still
		// dispatch by globalSequence in that case; collapsing it to a direct call of the
		// first formula would run every object through the first node's iteration function
		// (e.g. a Menger sponge rendered with the Mandelbulb formula as a featureless ball).
		QByteArray formulaSwitchCode;
		GenerateFormulaSwitchCode(m_allFormulasPreDedup, m_allFormulasPreDedup.size(),
			m_isHybrid || hasBooleanNodes || m_allFormulasPreDedup.size() > 1, formulaSwitchCode);

		// pass through define constants
		programEngine.append("#define USE_OPENCL 1\n");

		if (GetDoublePrecision()) programEngine.append("#define DOUBLE_PRECISION 1\n");

#ifdef _WIN32
		QString openclPathSlash = openclPath.replace("/", "\\"); // replace single slash with backslash
#else
		QString openclPathSlash = openclPath;
#endif

		CreateListOfIncludes(
			clHeaderFiles, openclPathSlash, params, openclEnginePath, programEngine, formulaSwitchCode);

		// main engine
		LoadSourceWithMainEngine(openclEnginePath, programEngine);

		// Write combined OpenCL source for debugging compiler errors
		// Line numbers in build logs correspond to this combined file (no headers)
		{
			QString combinedPath = systemDirectories.GetDataDirectoryHidden() + "openclKernelCombined.cl";
			QFile combinedFile(combinedPath);
			if (combinedFile.open(QIODevice::WriteOnly))
			{
				combinedFile.write(programEngine);
			}
		}

		// qDebug() << programEngine.toStdString().c_str();
	}
	catch (const QString &ex)
	{
		qCritical() << "OpenCl program error: " << ex;
		return false;
	}

	// setting build options
	SetUseBuildCache(!params->Get<bool>("opencl_disable_build_cache"));
	SetUseFastRelaxedMath(params->Get<bool>("opencl_use_fast_relaxed_math"));

	if (GetDoublePrecision() && params->Get<bool>("opencl_use_fast_relaxed_math")
			&& !definesCollector.contains("DOUBLE_FAST_RADIUS"))
	{
		definesCollector += " -DDOUBLE_FAST_RADIUS";
	}

	// building OpenCl kernel
	QString errorString;
	bool quiet = (compilerErrorOutput) ? true : false;

	// measure build time and log it
	QElapsedTimer timer;
	timer.start();
	if (Build(programEngine, &errorString, quiet))
	{
		programsLoaded = true;
	}
	else
	{
		programsLoaded = false;
		WriteLog(QString("Error while complining OpenCL program for [%1]").arg(settingsFile), 0);
		WriteLog(errorString, 0);
	}

	// return compiler error output if needed
	if (compilerErrorOutput) *compilerErrorOutput = errorString;

	WriteLogDouble(
		"cOpenClEngineRenderFractal: Opencl kernel build time [s]", timer.nsecsElapsed() / 1.0e9, 2);

	return programsLoaded;
}

// set parameters defining distance estimation method
void cOpenClEngineRenderFractal::SetParametersForDistanceEstimationMethod(
	cHybridFractalSequences *fractals, sParamRender *paramRender,
	std::shared_ptr<sRenderData> renderData)
{
	// DE parameters are taken directly from renderData/fractals; paramRender is kept
	// in the signature for symmetry with other SetParameters* methods
	Q_UNUSED(paramRender);
	// define distance estimation method using cHybridFractalSequences

	bool useAnalyticDEType = false;
	bool useDeltaDEType = false;
	bool useLinearDEFunction = false;
	bool useLogarithmicDEFunction = false;
	bool usePseudoKleinianDEFunction = false;
	bool useJosKleinianDEFunction = false;
	bool useCustomDEFunction = false;
	bool useMaxAxisDEFunction = false;
	bool useHybrid = false;
	bool hasBooleanSub = false;
	bool hasBooleanMul = false;
	bool hasHybridNodes = false;
	bool hasMorphUnion = false;

	for (int s = 0; s < fractals->GetNumberOfSequences(); s++)
	{
		const cHybridFractalSequences::sSequence *seq = fractals->GetSequence(s);
		fractal::enumDEType deType = seq->DEType;
		fractal::enumDEFunctionType deFunctionType = seq->DEFunctionType;

		if (deType == fractal::analyticDEType)
		{
			useAnalyticDEType = true;
		}
		if (deType == fractal::deltaDEType)
		{
			useDeltaDEType = true;
			switch (deFunctionType)
			{
				case fractal::linearDEFunction: useLinearDEFunction = true; break;
				case fractal::logarithmicDEFunction: useLogarithmicDEFunction = true; break;
				case fractal::pseudoKleinianDEFunction: usePseudoKleinianDEFunction = true; break;
				case fractal::josKleinianDEFunction: useJosKleinianDEFunction = true; break;
				case fractal::customDEFunction: useCustomDEFunction = true; break;
				case fractal::maxAxisDEFunction: useMaxAxisDEFunction = true; break;
				default: break;
			}
		}

		if (seq->isHybrid)
		{
			useHybrid = true;
		}
	}
	if (useAnalyticDEType) definesCollector += " -DANALYTIC_DE";

	// Check if any boolean nodes exist in the node tree (after BuildNodesData).
	// Some UI paths (view reset, trace behind) call SetParameters with a null
	// renderData, so the node scan must be guarded; without scene nodes there
	// is nothing to detect and the flags simply stay false.
	if (renderData)
	{
		for (const auto &node : renderData->nodesDataForRendering)
		{
			if (node.type == enumNodeType::booleanAdd || node.type == enumNodeType::booleanMul
					|| node.type == enumNodeType::booleanSub)
			{
				hasBooleanNodes = true;
			}
			if (node.type == enumNodeType::booleanSub)
			{
				hasBooleanSub = true;
			}
			if (node.type == enumNodeType::booleanMul)
			{
				hasBooleanMul = true;
			}
			if (node.type == enumNodeType::hybrid)
			{
				hasHybridNodes = true;
			}
			// heavy cbrt-bisection morph union kernel code is needed only when at least one
			// node actually requests it (enabled + weight morph type); otherwise the whole
			// smoothMorphUnion() block stays out of the compiled kernel
			if (node.smoothDECombineEnable && node.smoothDECombineType == 1)
			{
				hasMorphUnion = true;
			}
		}
	}

	if (hasBooleanNodes) definesCollector += " -DBOOLEAN_OPERATORS";
	if (hasHybridNodes) definesCollector += " -DHYBRID_NODES";

	if (hasBooleanSub) definesCollector += " -DBOOLEAN_SUB";
	if (hasBooleanMul) definesCollector += " -DBOOLEAN_MUL";
	if (hasMorphUnion) definesCollector += " -DSMOOTH_MORPH_UNION";

	if (useDeltaDEType) definesCollector += " -DDELTA_DE";

	if (useLinearDEFunction) definesCollector += " -DDELTA_LINEAR_DE";

	if (useLogarithmicDEFunction) definesCollector += " -DDELTA_LOG_DE";

	if (usePseudoKleinianDEFunction) definesCollector += " -DDELTA_PSEUDO_KLEINIAN_DE";

	if (useJosKleinianDEFunction) definesCollector += " -DDELTA_JOS_KLEINIAN_DE";

	if (useCustomDEFunction) definesCollector += " -DDELTA_DIFS_DE";

	if (useMaxAxisDEFunction) definesCollector += " -DDELTA_MAXAXIS_DE";

	if (useHybrid) definesCollector += " -DIS_HYBRID";
}

// create list of used fractal formulas
void cOpenClEngineRenderFractal::CreateListOfUsedFormulas(
	cHybridFractalSequences *fractals, std::shared_ptr<const cFractalContainer> fractalContainer)
{
	listOfUsedFormulas.clear();
	customFormulaCodes.clear();

	int formulaIndex = 0;
	for (int s = 0; s < fractals->GetNumberOfSequences(); s++)
	{
		const cHybridFractalSequences::sSequence *seq = fractals->GetSequence(s);
		for (int f = 0; f < seq->numberOfFractalsInTheSequence; f++)
		{
			const cHybridFractalSequences::sFractalData &fractData = seq->fractData[f];
			QString formulaName =
				QString::fromStdString(fractData.fractalFormulaObject->getInternalName());

			// handling custom formulas
			if (formulaName == "custom")
			{
				formulaName += QString::number(formulaIndex);
				QString formulaCode =
					fractalContainer->at(fractData.objectId - 1)->Get<QString>("formula_code");

				if (formulaCode.contains("CustomIteration("))
				{
					formulaCode =
						formulaCode.replace("CustomIteration", QString("Custom%1Iteration").arg(formulaIndex));
					formulaCode.replace("__constant sFractalCl *fractal", "__global sFractalCl *fractal");
					QFile qFile(
						systemDirectories.GetOpenCLTempFolder() + QDir::separator() + formulaName + ".cl");
					if (qFile.open(QIODevice::WriteOnly))
					{
						qFile.write(formulaCode.toUtf8());
						qFile.close();
					}
				}
				else
				{
					emit EmitErrorMessage(
						QObject::tr("Custom formula %1 has missing function name CustomIteration()!")
							.arg(formulaIndex),
						cErrorMessage::errorMessage, nullptr);
				}
				customFormulaCodes.append(formulaCode);
			}

			listOfUsedFormulas.append(formulaName);
			formulaIndex++;
		}
	}

	// adding #defines to the list
	for (int i = 0; i < listOfUsedFormulas.size(); i++)
	{
		QString internalID = toCamelCase(listOfUsedFormulas.at(i));
		QString functionName;
		if (internalID != "" && internalID != "None")
		{
			functionName = internalID.left(1).toUpper() + internalID.mid(1) + "Iteration";
		}
		else
		{
			functionName = "DummyIteration";
		}
		definesCollector += " -DFORMULA_ITER_" + QString::number(i) + "=" + functionName;
	}

	m_allFormulasPreDedup = listOfUsedFormulas;
	listOfUsedFormulas.removeDuplicates(); // eliminate duplicates
}

void cOpenClEngineRenderFractal::GenerateFormulaSwitchCode(
	const QStringList &formulas, int totalFormulaCount, bool needsSwitch, QByteArray &out)
{
	out.clear();

	if (formulas.isEmpty())
	{
		out.append("		z = DummyIteration(z, fractal, &aux);");
		return;
	}

	if (needsSwitch)
	{
		out.append("\t\tswitch (globalSequence)\n\t\t{\n");
		for (int i = 0; i < totalFormulaCount; i++)
		{
			QString functionName;
			if (i < formulas.size())
			{
				QString internalID = toCamelCase(formulas.at(i));
				if (internalID != "" && internalID != "None")
				{
					functionName = internalID.left(1).toUpper() + internalID.mid(1) + "Iteration";
				}
				else
				{
					functionName = "DummyIteration";
				}
			}
			else
			{
				functionName = "DummyIteration";
			}
			out.append(QString("\t\t\tcase %1: z = %2(z, fractal, &aux); break;\n")
					.arg(i)
					.arg(functionName)
					.toUtf8());
		}
		out.append("\t\t\tdefault: break;\n\t\t}\n");
	}
	else
	{
		QString internalID = toCamelCase(formulas.at(0));
		QString functionName;
		if (internalID != "" && internalID != "None")
		{
			functionName = internalID.left(1).toUpper() + internalID.mid(1) + "Iteration";
		}
		else
		{
			functionName = "DummyIteration";
		}
		out.append(("		z = " + functionName + "(z, fractal, &aux);").toUtf8());
	}
}

void cOpenClEngineRenderFractal::SetParametersForPerspectiveProjection(sParamRender *paramRender)
{
	// ---- perspective projections ------
	switch (paramRender->perspectiveType)
	{
		case params::perspThreePoint: definesCollector += " -DPERSP_THREE_POINT"; break;
		case params::perspEquirectangular: definesCollector += " -DPERSP_EQUIRECTANGULAR"; break;
		case params::perspFishEye: definesCollector += " -DPERSP_FISH_EYE"; break;
		case params::perspFishEyeCut: definesCollector += " -DPERSP_FISH_EYE_CUT"; break;
	}
}

void cOpenClEngineRenderFractal::SetParametersForShaders(
	sParamRender *paramRender, sRenderData *renderData)
{
	// ------------ enabling shaders ----------
	bool anyVolumetricShaderUsed = false;

	definesCollector += " -DMAX_RAYMARCHING=" + QString::number(paramRender->maxRaymarchingSteps);

	if (paramRender->ambientOcclusionEnabled)
	{
		if (paramRender->ambientOcclusionMode == params::AOModeFast)
			definesCollector += " -DAO_MODE_FAST";
		else if (paramRender->ambientOcclusionMode == params::AOModeMultipleRays)
			definesCollector += " -DAO_MODE_MULTIPLE_RAYS";
	}
	if (paramRender->slowShading) definesCollector += " -DSLOW_SHADING";

	if (renderData->lights.IsAnyLightEnabled())
	{
		definesCollector += " -DAUX_LIGHTS";

		bool anyLightVolumetric = false;
		bool anyLightVisible = false;
		bool anyLightCastShadows = false;
		bool anyLightConical = false;

		for (int l = 0; l < renderData->lights.GetNumberOfLights(); l++)
		{
			const cLight *light = renderData->lights.GetLight(l);

			if (light->enabled)
			{
				if (light->volumetric)
				{
					anyLightVolumetric = true;
					anyVolumetricShaderUsed = true;
				}

				if (light->visibility > 0.0 && light->type != cLight::lightDirectional)
				{
					anyLightVisible = true;
					anyVolumetricShaderUsed = true;
				}

				if (light->castShadows)
				{
					anyLightCastShadows = true;
				}

				if (light->type == cLight::lightConical)
				{
					anyLightConical = true;
				}
			}
		}

		if (anyLightVolumetric) definesCollector += " -DVOLUMETRIC_LIGHTS";
		if (anyLightVisible) definesCollector += " -DVISIBLE_AUX_LIGHTS";
		if (anyLightCastShadows) definesCollector += " -DSHADOWS";
		if (anyLightConical) definesCollector += " -DLIGHT_CONICAL";
	}

	if (paramRender->glowEnabled) definesCollector += " -DGLOW";

	if (paramRender->fogEnabled)
	{
		definesCollector += " -DBASIC_FOG";
		anyVolumetricShaderUsed = true;
		if (paramRender->fogCastShadows) definesCollector += " -DBASIC_FOG_CAST_SHADOWS";
	}
	if (paramRender->volFogEnabled && paramRender->volFogDensity > 0)
	{
		definesCollector += " -DVOLUMETRIC_FOG";
		anyVolumetricShaderUsed = true;
		if (paramRender->distanceFogShadows == true)
		{
			definesCollector += " -DDIST_FOG_SHADOWS";
		}
	}
	if (paramRender->iterFogEnabled == true)
	{
		definesCollector += " -DITER_FOG";
		anyVolumetricShaderUsed = true;
	}
	if (paramRender->fakeLightsEnabled == true)
	{
		definesCollector += " -DFAKE_LIGHTS";
		anyVolumetricShaderUsed = true;
		switch (paramRender->common.fakeLightsOrbitTrapShape)
		{
			case params::fakeLightsShapePoint: definesCollector += " -DFAKE_LIGHTS_POINT"; break;
			case params::fakeLightsShapeLine: definesCollector += " -DFAKE_LIGHTS_LINE"; break;
			case params::fakeLightsShapeCircle: definesCollector += " -DFAKE_LIGHTS_CIRCLE"; break;
			case params::fakeLightsShapeSquare: definesCollector += " -DFAKE_LIGHTS_SQUARE"; break;
			case params::fakeLightsShapeSphere: definesCollector += " -DFAKE_LIGHTS_SPHERE"; break;
			case params::fakeLightsShapeCube: definesCollector += " -DFAKE_LIGHTS_CUBE"; break;
			default: definesCollector += " -DFAKE_LIGHTS_POINT"; break;
		}
	}

	if (paramRender->cloudsEnable)
	{
		definesCollector += " -DCLOUDS";
		anyVolumetricShaderUsed = true;

		if (paramRender->cloudsCastShadows)
		{
			definesCollector += " -DCLOUDSSHADOWS";
		}
	}

	if (!anyVolumetricShaderUsed) definesCollector += " -DSIMPLE_GLOW";

	if (paramRender->DOFMonteCarlo)
	{
		definesCollector += " -DMONTE_CARLO";
		if (paramRender->DOFEnabled)
		{
			definesCollector += " -DMONTE_CARLO_DOF";
		}
		definesCollector += " -DMONTE_CARLO_ANTI_ALIASING";
		if (paramRender->DOFMonteCarloGlobalIllumination)
		{
			definesCollector += " -DMONTE_CARLO_DOF_GLOBAL_ILLUMINATION";
		}
		if (paramRender->DOFMonteCarloChromaticAberration)
		{
			definesCollector += " -DCHROMATIC_ABERRATION";
		}
		if (paramRender->monteCarloSoftShadows)
		{
			definesCollector += " -DMC_SOFT_SHADOWS";
		}
		if (paramRender->monteCarloGIVolumetric)
		{
			definesCollector += " -DMC_GI_VOLUMETRIC";
		}
		if (paramRender->monteCarloGIOfVolumetric)
		{
			definesCollector += " -DMC_GI_FOG_ILLUMINATION";
		}
		if (paramRender->monteCarloGIUseReflectance)
		{
			definesCollector += " -DMC_GI_USE_REFLECTANCE";
		}
	}
	if (paramRender->texturedBackground)
	{
		definesCollector += " -DTEXTURED_BACKGROUND";
		switch (paramRender->texturedBackgroundMapType)
		{
			case params::mapEquirectangular: definesCollector += " -DBACKGROUND_EQUIRECTANGULAR"; break;
			case params::mapDoubleHemisphere:
				definesCollector += " -DBACKGROUND_DOUBLE_HEMISPHERE";
				break;
			case params::mapFlat: definesCollector += " -DBACKGROUND_FLAT"; break;
		}
	}

	if (paramRender->antialiasingEnabled && !paramRender->DOFMonteCarlo)
	{
		definesCollector += " -DANTIALIASING";
	}

	if (paramRender->envMappingEnable && renderEngineMode == clRenderEngineTypeFull)
	{
		definesCollector += " -DUSE_ENV_MAPPING";
	}

	if (paramRender->rayleighScatteringBlue > 0.0 || paramRender->rayleighScatteringRed > 0.0)
		definesCollector += " -DRAYLEIGH_SCATTERING";
}

void cOpenClEngineRenderFractal::SetParametersForStereoscopic(sRenderData *renderData)
{
	if (renderData->stereo.GetMode() != cStereo::stereoDisabled)
		definesCollector += " -DSTEREOSCOPIC";

	if (renderData->stereo.GetMode() == cStereo::stereoRedCyan)
		definesCollector += " -DSTEREO_REYCYAN";

	if (renderData->stereo.GetMode() == cStereo::stereoLeftRight)
		definesCollector += " -DSTEREO_LEFTRIGHT";

	if (renderData->stereo.GetMode() == cStereo::stereoTopBottom)
		definesCollector += " -DSTEREO_TOPBOTTOM";

	if (renderData->stereo.GetMode() == cStereo::stereoLeftEyeOnly)
		definesCollector += " -DSTEREO_LEFTEYEONLY";

	if (renderData->stereo.GetMode() == cStereo::stereoRightEyeOnly)
		definesCollector += " -DSTEREO_RIGHTEYEONLY";

	if (renderData->stereo.GetForcedEye() == cStereo::eyeLeft)
		definesCollector += " -DSTEREO_FORCEDEYELEFT";

	if (renderData->stereo.GetForcedEye() == cStereo::eyeRight)
		definesCollector += " -DSTEREO_FORCEDEYERIGHT";
}

QMap<QString, int> cOpenClEngineRenderFractal::SetParametersAndDataForTextures(
	sRenderData *renderData)
{
	QMap<QString, int> textureIndexes;
	// --------------- textures dynamic data -----------------
	if (renderEngineMode == clRenderEngineTypeFull)
	{
		WriteLog(QString("Creating dynamic data for textures"), 2);
		int numberOfTextures = cOpenClTexturesData::CheckNumberOfTextures(
			renderData->textures, renderData->materials, renderData->lights);
		texturesData.reset(new cOpenClTexturesData(numberOfTextures));
		texturesData->ReserveHeader();
		texturesData->BuildAllTexturesData(
			renderData->textures, renderData->materials, renderData->lights, &textureIndexes);
		texturesData->FillHeader();

		inTextureBuffer = texturesData->GetData();
		if (numberOfTextures > 0) definesCollector += " -DUSE_TEXTURES";

		definesCollector += " -DNUMBER_OF_TEXTURES=" + QString::number(numberOfTextures);
		definesCollector += texturesData->GetDefinesCollector();
		WriteLogInt(QString("Created dynamic data for textures"), inTextureBuffer.size(), 2);
	}
	return textureIndexes;
}

void cOpenClEngineRenderFractal::SetParametersAndDataForMaterials(
	const QMap<QString, int> &textureIndexes, sRenderData *renderData, sParamRender *paramRender)
{
	// materials
	int materialsArraySize = dynamicData->BuildMaterialsData(renderData->materials, textureIndexes);
	definesCollector += " -DMAT_ARRAY_SIZE=" + QString::number(materialsArraySize);
	bool anyMaterialIsReflective = false;
	bool anyMaterialIsRefractive = false;
	bool anyMaterialHasSpecialColoring = false;
	bool anyMaterialHasIridescence = false;
	bool anyMaterialHasColoringEnabled = false;
	bool anyMaterialHasExtraColoringEnabled = false;
	bool anyMaterialHasTextureFractalize = false;
	bool anyMaterialHasRoughSurface = false;
	bool anyMaterialHasInnerColoring = false;
	bool anyMaterialHasSubsurfaceScattering = false;

	bool anyMaterialHasSurfaceGradient = false;
	bool anyMaterialHasSpecularGradient = false;
	bool anyMaterialHasDiffuseGradient = false;
	bool anyMaterialHasLuminosityGradient = false;
	bool anyMaterialHasRoughnessGradient = false;
	bool anyMaterialHasReflectanceGradient = false;
	bool anyMaterialHasTransparencyGradient = false;
	bool anyMaterialHasPerlin = false;
	bool anyMaterialHasPerlinColor = false;
	bool anyMaterialHasPerlinLuminosity = false;
	bool anyMaterialHasPerlinReflectance = false;
	bool anyMaterialHasPerlinTransparencyAlpha = false;
	bool anyMaterialHasPerlinTransparencyColor = false;
	bool anyMaterialHasPerlinDisplacement = false;

	for (auto const &material : renderData->materials) // for each material from materials
	{
		if (material.reflectance > 0.0f) anyMaterialIsReflective = true;
		if (material.transparencyOfSurface > 0.0f) anyMaterialIsRefractive = true;
		if (material.fractalColoring.coloringAlgorithm != fractalColoring_Standard)
			anyMaterialHasSpecialColoring = true;
		if (material.iridescenceEnabled) anyMaterialHasIridescence = true;
		if (material.useColorsFromPalette) anyMaterialHasColoringEnabled = true;
		if (material.fractalColoring.extraColorEnabledFalse) anyMaterialHasExtraColoringEnabled = true;
		if (material.textureFractalize) anyMaterialHasTextureFractalize = true;
		if (material.roughSurface) anyMaterialHasRoughSurface = true;
		if (material.insideColoringEnable) anyMaterialHasInnerColoring = true;
		if (material.subsurfaceScattering) anyMaterialHasSubsurfaceScattering = true;

		if (material.surfaceGradientEnable) anyMaterialHasSurfaceGradient = true;
		if (material.specularGradientEnable) anyMaterialHasSpecularGradient = true;
		if (material.diffuseGradientEnable) anyMaterialHasDiffuseGradient = true;
		if (material.luminosityGradientEnable) anyMaterialHasLuminosityGradient = true;
		if (material.roughnessGradientEnable) anyMaterialHasRoughnessGradient = true;
		if (material.reflectanceGradientEnable) anyMaterialHasReflectanceGradient = true;
		if (material.transparencyGradientEnable) anyMaterialHasTransparencyGradient = true;
		if (material.perlinNoiseEnable) anyMaterialHasPerlin = true;
		if (material.perlinNoiseColorEnable) anyMaterialHasPerlinColor = true;
		if (material.perlinNoiseDisplacementEnable) anyMaterialHasPerlinDisplacement = true;
		if (material.perlinNoiseLuminosityEnable) anyMaterialHasPerlinLuminosity = true;
		if (material.perlinNoiseReflectanceEnable) anyMaterialHasPerlinReflectance = true;
		if (material.perlinNoiseTransparencyColorEnable) anyMaterialHasPerlinTransparencyColor = true;
		if (material.perlinNoiseTransparencyAlphaEnable) anyMaterialHasPerlinTransparencyAlpha = true;
	}
	if (anyMaterialIsReflective) definesCollector += " -DUSE_REFLECTANCE";

	if (anyMaterialIsRefractive) definesCollector += " -DUSE_REFRACTION";

	if (anyMaterialHasSpecialColoring) definesCollector += " -DUSE_COLORING_MODES";

	if (anyMaterialHasIridescence) definesCollector += " -DUSE_IRIDESCENCE";

	if (renderEngineMode != clRenderEngineTypeFast && anyMaterialHasColoringEnabled)
		definesCollector += " -DUSE_FRACTAL_COLORING";

	if (anyMaterialHasExtraColoringEnabled) definesCollector += " -DUSE_EXTRA_COLORING";

	if (anyMaterialHasRoughSurface) definesCollector += " -DUSE_ROUGH_SURFACE";

	if (anyMaterialHasInnerColoring) definesCollector += " -DUSE_INNER_COLORING";

	if (anyMaterialHasSubsurfaceScattering) definesCollector += " -DUSE_SUBSURFACE_SCATTERING";

	if (((anyMaterialIsReflective || anyMaterialIsRefractive) && paramRender->raytracedReflections)
			|| paramRender->DOFMonteCarloGlobalIllumination)
	{
		definesCollector += " -DREFLECTIONS_MAX=" + QString::number(paramRender->reflectionsMax + 1);
	}
	else
	{
		paramRender->reflectionsMax = 0;
		definesCollector += " -DREFLECTIONS_MAX=1";
	}

	if (anyMaterialHasTextureFractalize && renderEngineMode != clRenderEngineTypeFast)
		definesCollector += " -DFRACTALIZE_TEXTURE";

	if (anyMaterialHasSurfaceGradient) definesCollector += " -DUSE_SURFACE_GRADIENT";
	if (anyMaterialHasSpecularGradient) definesCollector += " -DUSE_SPECULAR_GRADIENT";
	if (anyMaterialHasDiffuseGradient) definesCollector += " -DUSE_DIFFUSE_GRADIENT";
	if (anyMaterialHasLuminosityGradient) definesCollector += " -DUSE_LUMINOSITY_GRADIENT";
	if (anyMaterialHasRoughnessGradient) definesCollector += " -DUSE_ROUGHNESS_GRADIENT";
	if (anyMaterialHasReflectanceGradient) definesCollector += " -DUSE_REFLECTANCE_GRADIENT";
	if (anyMaterialHasTransparencyGradient) definesCollector += " -DUSE_TRANSPARENCY_GRADIENT";

	if (renderEngineMode != clRenderEngineTypeFast && anyMaterialHasPerlin)
	{
		definesCollector += " -DUSE_PERLIN_NOISE";

		if (anyMaterialHasPerlinColor) definesCollector += " -DUSE_PERLIN_NOISE_COLOR";
		if (anyMaterialHasPerlinDisplacement) definesCollector += " -DUSE_PERLIN_NOISE_DISPLACEMENT";
		if (anyMaterialHasPerlinLuminosity) definesCollector += " -DUSE_PERLIN_NOISE_LUMINOSITY";
		if (anyMaterialHasPerlinReflectance) definesCollector += " -DUSE_PERLIN_NOISE_REFLECTANCE";
		if (anyMaterialHasPerlinTransparencyColor)
			definesCollector += " -DUSE_PERLIN_NOISE_TRANSPARENCY_COLOR";
		if (anyMaterialHasPerlinTransparencyAlpha)
			definesCollector += " -DUSE_PERLIN_NOISE_TRANSPARENCY_ALPHA";
	}
}

// create dynamic data for AO colored vectors
void cOpenClEngineRenderFractal::DynamicDataForAOVectors(
	std::shared_ptr<const sParamRender> paramRender, std::shared_ptr<sRenderData> renderData)
{
	// AO colored vectors
	std::unique_ptr<cRenderWorker> tempRenderWorker(
		new cRenderWorker(paramRender, nullptr, nullptr, renderData, nullptr));
	tempRenderWorker->PrepareAOVectors();
	const sVectorsAround *AOVectors = tempRenderWorker->getAOVectorsAround();
	int numberOfVectors = tempRenderWorker->getAoVectorsCount();
	dynamicData->BuildAOVectorsData(AOVectors, numberOfVectors);
}

void cOpenClEngineRenderFractal::SetParametersForIterationWeight(cHybridFractalSequences *fractals)
{
	bool weightUsed = false;
	for (int s = 0; s < fractals->GetNumberOfSequences(); s++)
	{
		const cHybridFractalSequences::sSequence *seq = fractals->GetSequence(s);
		for (int f = 0; f < seq->numberOfFractalsInTheSequence; f++)
		{
			if (seq->fractData[f].formulaWeight != 1.0)
			{
				weightUsed = true;
				break;
			}
		}
		if (weightUsed) break;
	}
	if (weightUsed) definesCollector += " -DITERATION_WEIGHT";
}

void cOpenClEngineRenderFractal::SetParameters(
	std::shared_ptr<const cParameterContainer> paramContainer,
	std::shared_ptr<const cFractalContainer> fractalContainer,
	std::shared_ptr<sParamRender> paramRender, std::shared_ptr<cHybridFractalSequences> fractals,
	std::shared_ptr<sRenderData> renderData, bool meshExportModeEnable)
{
	WriteLog(QString("Setting parameters for OpenCL rendering"), 2);

	meshExportMode = meshExportModeEnable;
	reservedGpuTime = paramContainer->Get<double>("opencl_reserved_gpu_time");

	const QString precision =
		paramContainer->GetAsOneParameter("opencl_precision").GetValueByEnumeration();
	bool doublePrecisionMode = (precision == "double");

	if (doublePrecisionMode && !hardware->IsDoublePrecisionSupported())
	{
		WriteLog(QString("Double precision was requested, but the selected OpenCL devices do not "
										 "support FP64 (cl_khr_fp64). Falling back to single precision."),
			0);
		doublePrecisionMode = false;
	}
	SetDoublePrecision(doublePrecisionMode);

	constantInBuffer.reset(new sClInConstants);
	if (doublePrecisionMode) constantInBufferD.reset(new sClInConstantsD);

	if (meshExportMode)
	{
		constantInMeshExportBuffer.reset(new sClMeshExport);
		if (doublePrecisionMode) constantInMeshExportBufferD.reset(new sClMeshExportD);
	}

	definesCollector.clear();

	renderEngineMode = enumClRenderEngineMode(paramContainer->Get<int>("opencl_mode"));
	hasBooleanNodes = false;
	m_isHybrid = false;

	// update camera rotation data (needed for simplified calculation in opencl kernel)
	cCameraTarget cameraTarget(paramRender->camera, paramRender->target, paramRender->topVector);
	paramRender->viewAngle = cameraTarget.GetRotation() * 180.0 / M_PI;
	paramRender->resolution = 1.0 / paramRender->imageHeight;

	if (renderEngineMode == clRenderEngineTypeFull) definesCollector += " -DFULL_ENGINE";
	if (meshExportMode) definesCollector += " -DMESH_EXPORT";
	if (distanceMode) definesCollector += " -DDISTANCE_CALCULATION_MODE";
	if (paramRender->limitsEnabled) definesCollector += " -DLIMITS_ENABLED";
	if (paramRender->advancedQuality) definesCollector += " -DADVANCED_QUALITY";
	if (paramContainer->Get<bool>("optional_image_channels_enabled"))
		definesCollector += " -DOPTIONAL_IMAGE_CHANNELS";

	// Set the object tree traversal stack size in calculate_distance.cl dynamically,
	// based on the actual scene node nesting depth. This allows trees deeper than the
	// previously hard-coded 10 levels. The fallback value here and the #ifndef guard
	// in the .cl file must be kept in sync.
	{
		int treeLevels = 10;
		if (renderData)
		{
			treeLevels = GetObjectTreeRequiredStackDepth(renderData->nodesDataForRendering);
		}
		definesCollector += " -DMAX_TREE_LEVELS=" + QString::number(treeLevels);
	}

	// define distance estimation method
	SetParametersForDistanceEstimationMethod(fractals.get(), paramRender.get(), renderData);

	CreateListOfUsedFormulas(fractals.get(), fractalContainer);

	// check if any sequence is hybrid
	for (int s = 0; s < fractals->GetNumberOfSequences(); s++)
	{
		if (fractals->GetSequence(s)->isHybrid)
		{
			m_isHybrid = true;
			break;
		}
	}

	if (paramRender->common.foldings.boxEnable) definesCollector += " -DBOX_FOLDING";
	if (paramRender->common.foldings.sphericalEnable) definesCollector += " -DSPHERICAL_FOLDING";
	if (paramRender->interiorMode) definesCollector += " -DINTERIOR_MODE";

	SetParametersForIterationWeight(fractals.get());

	// ---- perspective projections ------
	SetParametersForPerspectiveProjection(paramRender.get());

	//----------- create dynamic data -----------
	WriteLog(QString("Creating dynamic data for OpenCL rendering"), 2);
	dynamicData.reset(new cOpenClDynamicData(8));
	dynamicData->SetDoublePrecision(doublePrecisionMode);
	dynamicData->ReserveHeader();

	// ------------ enabling shaders ----------
	if (renderData)
	{
		SetParametersForShaders(paramRender.get(), renderData.get());

		SetParametersForStereoscopic(renderData.get());

		WriteLogDouble("Constant buffer size [KB]",
			(dynamicData->GetDoublePrecision() ? sizeof(sClInConstantsD) : sizeof(sClInConstants)) / 1024.0,
			2);

		//---------- DYNAMIC DATA -------------

		renderData->ValidateObjects();

		QMap<QString, int> textureIndexes = SetParametersAndDataForTextures(renderData.get());

		// materials
		SetParametersAndDataForMaterials(textureIndexes, renderData.get(), paramRender.get());

		// AO colored vectors
		DynamicDataForAOVectors(paramRender, renderData);

		// random lights
		dynamicData->BuildLightsData(&renderData->lights, textureIndexes);
	}

	definesCollector += dynamicData->BuildPrimitivesData(&paramRender->primitives);
	if (paramRender->primitives.GetNumberOfPrimivives() > 0) definesCollector += " -DUSE_PRIMITIVES";

	if (renderData)
	{
		dynamicData->BuildObjectsData(&renderData->objectData);
		dynamicData->BuildNodesData(&renderData->nodesDataForRendering);
		dynamicData->BuildHybridSequencesData(&renderData->hybridFractalSequences);
		dynamicData->BuildFractalData(&renderData->hybridFractalSequences);
	}

	dynamicData->FillHeader();

	inBuffer = dynamicData->GetData();
	WriteLogInt(QString("Created dynamic data for OpenCL rendering"), inBuffer.size(), 2);

	//---------------- another parameters -------------
	autoRefreshMode = paramContainer->Get<bool>("auto_refresh");
	bool antiAliasing =
		paramRender->antialiasingEnabled && renderEngineMode == clRenderEngineTypeFull;
	monteCarlo =
		(paramRender->DOFMonteCarlo && renderEngineMode != clRenderEngineTypeFast) || antiAliasing;

	// copy all cl parameters to constant buffer
	constantInBuffer->params = clCopySParamRenderCl(*paramRender);

	constantInBuffer->params.viewAngle = toClFloat3(paramRender->viewAngle * M_PI / 180.0);

	if (constantInBufferD)
	{
		constantInBufferD->params = clCopySParamRenderClD(*paramRender);
		constantInBufferD->params.viewAngle =
			toClDouble3(paramRender->viewAngle * M_PI / 180.0);
	}

	// buffer for Perlin noise seeds
	perlinNoiseSeeds.resize(perlinNoiseArraySize);
	std::unique_ptr<cPerlinNoiseOctaves> perlinNoise(
		new cPerlinNoiseOctaves(paramRender->cloudsRandomSeed));
	std::uint8_t *seeds = perlinNoise->GetSeeds();
	for (int i = 0; i < perlinNoiseArraySize; i++)
	{
		perlinNoiseSeeds[i] = seeds[i];
	}

	useOptionalImageChannels = paramContainer->Get<bool>("optional_image_channels_enabled");
	// Sequence data is now passed through dynamic data via BuildHybridSequencesData
}

void cOpenClEngineRenderFractal::RegisterInputOutputBuffers(
	std::shared_ptr<const cParameterContainer> params)
{
	Q_UNUSED(params);

	if (meshExportMode)
	{
		const size_t realSize =
			GetDoublePrecision() ? sizeof(cl_double) : sizeof(cl_float);

		// buffer for distances
		outputBuffers[0] << sClInputOutputBuffer(realSize,
			constantInMeshExportBuffer->sliceHeight * constantInMeshExportBuffer->sliceWidth,
			"mesh-distances-buffer");

		// buffer for colors
		outputBuffers[0] << sClInputOutputBuffer(realSize,
			constantInMeshExportBuffer->sliceHeight * constantInMeshExportBuffer->sliceWidth,
			"mesh-colors-buffer");

		// buffer for colors
		outputBuffers[0] << sClInputOutputBuffer(sizeof(int),
			constantInMeshExportBuffer->sliceHeight * constantInMeshExportBuffer->sliceWidth,
			"mesh-iterations-buffer");
	}
	else if (distanceMode)
	{
		// buffer for distances
		const size_t realSize = GetDoublePrecision() ? sizeof(cl_double) : sizeof(cl_float);
		outputBuffers[0] << sClInputOutputBuffer(realSize, 1, "distance-buffer");
	}
	else
	{
		// output buffers for rendering
		outputBuffers.clear();
		for (int d = 0; d < hardware->getEnabledDevices().size(); d++)
		{
			outputBuffers.append(listOfBuffers());
			outputBuffers[d] << sClInputOutputBuffer(
				sizeof(sClPixel), optimalJob.stepSize, "output-buffer");
		}
	}
}

// pre-allocate all needed OpenCL buffers
bool cOpenClEngineRenderFractal::PreAllocateBuffers(
	std::shared_ptr<const cParameterContainer> params)
{
	cOpenClEngine::PreAllocateBuffers(params);

	Q_UNUSED(params);

	cl_int err;

	// allocating input buffers for each device
	for (int d = 0; d < hardware->getEnabledDevices().size(); d++)
	{
		if (hardware->ContextCreated())
		{
			WriteLog(QString("Allocating OpenCL buffer for constants"), 2);

			const size_t constantBufferSize =
				GetDoublePrecision() ? sizeof(sClInConstantsD) : sizeof(sClInConstants);
			void *constantBufferData =
				GetDoublePrecision() ? static_cast<void *>(constantInBufferD.get())
														 : static_cast<void *>(constantInBuffer.get());
			inCLConstBuffer.append(std::shared_ptr<cl::Buffer>(new cl::Buffer(
				*hardware->getContext(d), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, constantBufferSize,
				constantBufferData, &err)));
			if (!checkErr(err,
						"cl::Buffer(*hardware->getContext(), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, "
						"sizeof(sClInConstants), constantInBuffer, &err)"))
			{
				emit EmitErrorMessage(
					QObject::tr("OpenCL %1 cannot be created!").arg(QObject::tr("buffer for constants")),
					cErrorMessage::errorMessage, nullptr);
				return false;
			}

			if (meshExportMode)
			{
				WriteLog(QString("Allocating OpenCL buffer for mesh constants"), 2);

				const size_t meshExportBufferSize =
					GetDoublePrecision() ? sizeof(sClMeshExportD) : sizeof(sClMeshExport);
				void *meshExportBufferData =
					GetDoublePrecision() ? static_cast<void *>(constantInMeshExportBufferD.get())
														 : static_cast<void *>(constantInMeshExportBuffer.get());
				inCLConstMeshExportBuffer.append(std::shared_ptr<cl::Buffer>(new cl::Buffer(
					*hardware->getContext(d), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, meshExportBufferSize,
					meshExportBufferData, &err)));
				if (!checkErr(err,
							"cl::Buffer(*hardware->getContext(), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, "
							"sizeof(inCLConstMeshExportBuffer), constantInBuffer, &err)"))
				{
					emit EmitErrorMessage(
						QObject::tr("OpenCL %1 cannot be created!").arg(QObject::tr("buffer for constants")),
						cErrorMessage::errorMessage, nullptr);
					return false;
				}
			}

			// this buffer will be used for color palettes, lights, etc...
			WriteLog(QString("Allocating OpenCL buffer for dynamic data"), 2);

			inCLBuffer.append(std::shared_ptr<cl::Buffer>(new cl::Buffer(*hardware->getContext(d),
				CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR, size_t(inBuffer.size()), inBuffer.data(), &err)));
			if (!checkErr(err,
						"Buffer::Buffer(*hardware->getContext(), CL_MEM_READ_ONLY | CL_MEM_USE_HOST_PTR, "
						"sizeof(sClInBuff), inBuffer, &err)"))
			{
				emit EmitErrorMessage(
					QObject::tr("OpenCL %1 cannot be created!").arg(QObject::tr("buffer for variable data")),
					cErrorMessage::errorMessage, nullptr);
				return false;
			}

			if (renderEngineMode == clRenderEngineTypeFull && !distanceMode)
			{
				WriteLog(QString("Allocating OpenCL buffer for texture data"), 2);

				// this buffer will be used for textures
				inCLTextureBuffer.append(std::shared_ptr<cl::Buffer>(
					new cl::Buffer(*hardware->getContext(d), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
						size_t(inTextureBuffer.size()), inTextureBuffer.data(), &err)));
				if (!checkErr(err,
							"Buffer::Buffer(*hardware->getContext(), CL_MEM_READ_ONLY | CL_MEM_USE_HOST_PTR, "
							"sizeof(sClInBuff), inBuffer, &err)"))
				{
					emit EmitErrorMessage(
						QObject::tr("OpenCL %1 cannot be created!").arg(QObject::tr("buffer for texture data")),
						cErrorMessage::errorMessage, nullptr);
					return false;
				}
			}

			if (renderEngineMode != clRenderEngineTypeFast && !meshExportMode && !distanceMode)
			{
				// this buffer will be used for Perlin noise seeds.
				WriteLog(QString("Allocating OpenCL buffer for perlin noise seeds"), 2);

				inCLPerlinNoiseSeedsBuffer.append(std::shared_ptr<cl::Buffer>(
					new cl::Buffer(*hardware->getContext(d), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
						size_t(perlinNoiseSeeds.size() * sizeof(cl_uchar)), perlinNoiseSeeds.data(), &err)));
				if (!checkErr(err,
							"Buffer::Buffer(*hardware->getContext(), CL_MEM_READ_ONLY | CL_MEM_USE_HOST_PTR, "
							"sizeof(perlinNoiseSeeds), perlinNoiseSeeds, &err)"))
				{
					emit EmitErrorMessage(QObject::tr("OpenCL %1 cannot be created!")
																	.arg(QObject::tr("buffer for perlin noise seeds")),
						cErrorMessage::errorMessage, nullptr);
					return false;
				}
			}
		}
		else
		{
			emit EmitErrorMessage(
				QObject::tr("OpenCL context is not ready"), cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}
	return true;
}

// create threads for OpenCL workers

// each thread will run one OpenCL worker
// each worker will use its own OpenCL command queue and kernel
// each worker will process its own part of image
// all workers will use shared input and output buffers
// output buffer will be read by output queue
// all workers will use shared pixel mask
// stopRequest is used to stop all workers when needed
// all workers will use shared scheduler to get jobs

void cOpenClEngineRenderFractal::CreateThreadsForOpenCLWorkers(int numberOfOpenCLWorkers,
	const std::shared_ptr<cOpenClScheduler> &scheduler, quint64 width, quint64 height,
	const std::shared_ptr<cOpenCLWorkerOutputQueue> &outputQueue, int numberOfSamples,
	int antiAliasingDepth, QList<std::shared_ptr<QThread>> &threads,
	QList<std::shared_ptr<cOpenClWorkerThread>> &workers, bool *stopRequest)
{
	for (int d = 0; d < numberOfOpenCLWorkers; d++)
	{
		// allocating memory for threads and workers
		WriteLog(QString("Thread for OpenCL worker") + QString::number(d) + " create", 3);
		threads.append(std::shared_ptr<QThread>(new QThread));
		workers.append(
			std::shared_ptr<cOpenClWorkerThread>(new cOpenClWorkerThread(this, scheduler, d)));
		// pushing data to workers
		workers[d]->setImageWidth(width);
		workers[d]->setImageHeight(height);
		workers[d]->setOptimalStepX(optimalJob.stepSizeX);
		workers[d]->setOptimalStepY(optimalJob.stepSizeY);
		workers[d]->setHardware(hardware);
		workers[d]->setClKernel(clKernels[d]);
		workers[d]->setClQueue(clQueues[d]);
		workers[d]->setInputAndOutputBuffers(inputAndOutputBuffers[0]); // 0 because not used
		workers[d]->setOutputBuffers(outputBuffers[d]);
		workers[d]->setOutputQueue(outputQueue);
		workers[d]->setPixelMask(&pixelMask);
		workers[d]->setMaxMonteCarloSamples(numberOfSamples);
		workers[d]->setAntiAliasingDepth(antiAliasingDepth);
		workers[d]->setStopRequest(stopRequest);
		workers[d]->setReservedGpuTime(reservedGpuTime);
		workers[d]->setFullEngineFlag(bool(renderEngineMode == clRenderEngineTypeFull));
		workers[d]->setMaxWorkgroupSize(
			int(hardware->getSelectedDevicesInformation().at(d).maxWorkGroupSize));
		workers[d]->setSettingsFile(settingsFile);
		// stating threads
		workers[d]->moveToThread(threads[d].get());
		QObject::connect(
			threads[d].get(), SIGNAL(started()), workers[d].get(), SLOT(ProcessRenderingLoop()));
		QObject::connect(workers[d].get(), SIGNAL(finished()), threads[d].get(), SLOT(quit()));
		connect(workers[d].get(),
			SIGNAL(showErrorMessage(QString, cErrorMessage::enumMessageType, QWidget *)), gErrorMessage,
			SLOT(slotShowMessage(QString, cErrorMessage::enumMessageType, QWidget *)));
		threads[d]->setObjectName("OpenCLWorker #" + QString::number(d));
		threads[d]->start();
		threads[d]->setPriority(systemData.GetQThreadPriority(systemData.threadsPriority));
		WriteLog(QString("Thread ") + QString::number(d) + " started", 3);
	}
}

// mix new pixel color with old pixel color based on monte carlo loop count
sRGBFloat cOpenClEngineRenderFractal::MCMixColor(
	const cOpenCLWorkerOutputQueue::sClSingleOutput &output, const sRGBFloat &pixel,
	const sRGBFloat &oldPixel)
{
	sRGBFloat newPixel;
	if (output.monteCarloLoop == 1)
	{
		newPixel = pixel;
	}
	else
	{
		float mixFactor = 1.0f / output.monteCarloLoop;
		newPixel.R = oldPixel.R * (1.0f - mixFactor) + pixel.R * mixFactor;
		newPixel.G = oldPixel.G * (1.0f - mixFactor) + pixel.G * mixFactor;
		newPixel.B = oldPixel.B * (1.0f - mixFactor) + pixel.B * mixFactor;
	}
	return newPixel;
}

// put pixel data to image
void cOpenClEngineRenderFractal::PutMultiPixel(quint64 xx, quint64 yy, const sRGBFloat &newPixel,
	unsigned short newAlpha, const sRGB8 &color, float zDepth, unsigned short opacity, cImage *image)
{
	image->PutPixelImage(xx, yy, newPixel);
	image->PutPixelZBuffer(xx, yy, zDepth);
	image->PutPixelAlpha(xx, yy, newAlpha);
	image->PutPixelColor(xx, yy, color);
	image->PutPixelOpacity(xx, yy, opacity);
}

// put optional pixel data for optional image channels
void cOpenClEngineRenderFractal::PutMultiPixelOptional(quint64 xx, quint64 yy,
	const sRGBFloat &color, const sRGBFloat &normal, const sRGBFloat &specular,
	const sRGBFloat &world, const sRGBFloat &shadows, const sRGBFloat &gi, const sRGBFloat &ao,
	const sRGBFloat &notDenoised, std::shared_ptr<cImage> &image)
{
	if (image->GetImageOptional()->optionalDiffuse)
		image->PutPixelDiffuse(xx, yy, sRGBFloat(color.R, color.G, color.B));
	if (image->GetImageOptional()->optionalNormal)
		image->PutPixelNormal(xx, yy, sRGBFloat(normal.R, normal.G, normal.B));
	if (image->GetImageOptional()->optionalSpecular)
		image->PutPixelSpecular(xx, yy, sRGBFloat(specular.R, specular.G, specular.B));
	if (image->GetImageOptional()->optionalWorld)
		image->PutPixelWorld(xx, yy, sRGBFloat(world.R, world.G, world.B));
	if (image->GetImageOptional()->optionalShadows)
		image->PutPixelShadows(xx, yy, sRGBFloat(shadows.R, shadows.G, shadows.B));
	if (image->GetImageOptional()->optionalGlobalIlluination)
		image->PutPixelGlobalIllumination(xx, yy, sRGBFloat(gi.R, gi.G, gi.B));
	if (image->GetImageOptional()->optionalAmbientOcclusion)
		image->PutPixelAmbientOcclusion(xx, yy, sRGBFloat(ao.R, ao.G, ao.B));
	if (image->GetImageOptional()->optionalNotDenoised)
		image->PutPixelNotDenoised(xx, yy, sRGBFloat(notDenoised.R, notDenoised.G, notDenoised.B));
}

// periodic refresh of tiles during rendering
int cOpenClEngineRenderFractal::PeriodicRefreshOfTiles(int lastRefreshTime,
	QElapsedTimer &timerImageRefresh, std::shared_ptr<cImage> image, QList<QRect> &lastRenderedRects,
	QList<sRenderedTileData> &listOfRenderedTilesData)
{
	timerImageRefresh.restart();
	image->NullPostEffect(&lastRenderedRects);
	image->CompileImage(&lastRenderedRects);
	if (image->IsPreview())
	{
		image->ConvertTo8bitCharFromList(&lastRenderedRects);
		image->UpdatePreview(&lastRenderedRects);
		emit sendRenderedTilesList(listOfRenderedTilesData);
		updateImage();
	}
	lastRefreshTime = timerImageRefresh.nsecsElapsed() / lastRenderedRects.size();
	lastRenderedRects.clear();
	listOfRenderedTilesData.clear();
	timerImageRefresh.restart();
	return lastRefreshTime;
}

void cOpenClEngineRenderFractal::FinallRefreshOfImage(
	QList<QRect> lastRenderedRects, std::shared_ptr<cImage> image)
{
	QElapsedTimer timerImageRefresh;
	timerImageRefresh.start();
	image->NullPostEffect(&lastRenderedRects);
	image->CompileImage(&lastRenderedRects);
	if (image->IsPreview())
	{
		image->ConvertTo8bitCharFromList(&lastRenderedRects);
		image->UpdatePreview(&lastRenderedRects);
		updateImage();
	}
	lastRenderedRects.clear();
}

void cOpenClEngineRenderFractal::ConcurentProcessTile(sConcurentTileProcess &data)
{
	const cOpenCLWorkerOutputQueue::sClSingleOutput &output = data.tile;
	std::shared_ptr<cImage> image = data.image;

	// updating rendered tiles counter
	data.inOut->tilesRenderedCounter++;

	// getting job dimensions
	quint64 jobWidth = output.jobWidth;
	quint64 jobHeight = output.jobHeight;
	quint64 jobX = output.jobX;
	quint64 jobY = output.jobY;

	// updating rendered pixels counter
	data.inOut->pixelsRendered += jobWidth * jobHeight;

	// variables for noise estimation
	float monteCarloNoiseSum = 0.0;
	float maxNoise = 0.0;
	float maxBrightness = 0.0;
	float minBrightness = 100.0;

	float maxEdge = 0.0;

	int pixelsToDoCounter = 0;

	// check if anti-aliasing depth is finished
	bool anitiAliasingDepthFinished = true;
	if (data.in->useAntiAliasing)
	{
		if (output.monteCarloLoop == 1)
			anitiAliasingDepthFinished = true;
		else
		{
			if (output.monteCarloLoop + 1 != data.in->aaSampleNumberTable.at(output.aaDepth - 1))
				anitiAliasingDepthFinished = false;
		}
	}

	std::vector<bool> returnedMask;

	// update pixel mask based on output data
	// for pixel-level optimization with monte carlo
	if (data.in->monteCarlo && data.in->pixelLevelOptimization)
	{
		returnedMask.resize(data.in->optimalJob->stepSizeX * data.in->optimalJob->stepSizeY);
		std::fill(returnedMask.begin(), returnedMask.end(), 0);
		for (int i = 0; i < static_cast<int>(output.sequenceSize); i++)
		{
			int seq = output.pixelSequence[i];
			int x = seq % jobWidth;
			int y = seq / jobWidth;
			returnedMask[x + y * jobWidth] = true;
		}
	}

	// buffer for individual noise levels for visualization
	std::vector<float> individualNoiseLevels(jobWidth * jobHeight, -1000.0f);

	// per-tile render statistics aggregation (sClPixel payload, full engine only);
	// merged into the shared statistics under the tile mutex at the end of the loop
	// (statsDeCalls is transferred per pixel but not consumed yet)
	unsigned long long tileItersSum = 0;
	unsigned long long tileRaymarchings = 0;
	unsigned long long tileMissedDE = 0;
	unsigned long long tileRenderedPixels = 0;
	cHistogram tileHistIter;
	cHistogram tileHistStep;
	if (data.in->collectStatistics)
	{
		tileHistIter.Resize(data.renderData->statistics.histogramIterations.GetSize());
		tileHistStep.Resize(data.renderData->statistics.histogramStepCount.GetSize());
	}

	// processing pixels of tile
	for (quint64 y = 0; y < jobHeight; y++)
	{
		for (quint64 x = 0; x < jobWidth; x++)
		{
			// getting pixel from output buffer
			sClPixel pixelCl = reinterpret_cast<const sClPixel *>(
				output.outputBuffers.at(data.in->outputIndex).data.data())[x + y * jobWidth];
			sRGBFloat pixel = {pixelCl.image.s0, pixelCl.image.s1, pixelCl.image.s2};
			sRGB8 color = {pixelCl.color.s0, pixelCl.color.s1, pixelCl.color.s2};
			unsigned short opacity = pixelCl.opacity;
			unsigned short alpha = pixelCl.alpha;

			size_t xx = x + jobX;
			size_t yy = y + jobY;

			// render statistics: pixel payload is valid only for pixels re-rendered
			// in this pass (masked pixels keep stale data from the output buffer)
			if (data.in->collectStatistics
					&& (!data.in->monteCarlo || !data.in->pixelLevelOptimization
							|| returnedMask[x + y * jobWidth]))
			{
				tileItersSum += pixelCl.statsItersSum;
				tileRaymarchings += pixelCl.statsRaymarchings;
				tileMissedDE += pixelCl.statsMissedDE;
				if (pixelCl.statsFlags & 1)
				{
					tileHistIter.Add((int)pixelCl.statsHitIters);
					tileHistStep.Add((int)pixelCl.statsStepCount);
				}
				// in MC mode the pixel count is handled on tile level (first pass);
				// for single-pass rendering count every painted pixel here
				if (!data.in->monteCarlo) tileRenderedPixels++;
			}

			// if MC then paint pixels and calculate noise statistics
			if (data.in->monteCarlo)
			{
				if (data.in->pixelLevelOptimization
						&& !returnedMask[x + y * jobWidth]) // skip masked pixels
				// painting pixels with reduced opacity (averaging of MC samples)
				{
					// paint pixel with zero contribution
					if (data.in->useDenoiser)
					{
						data.denoiser->UpdatePixel(int(xx), int(yy), image->GetPixelImage(xx, yy),
							image->GetPixelZBuffer(xx, yy), 0.0f); // use zero noise for masked pixels
					}

					// mark pixel as done
					if (!data.inOut->donePixelsMask[xx + yy * data.in->width])
						data.inOut->maskedPixelsCounter++;
					data.inOut->donePixelsMask[xx + yy * data.in->width] = true;
					continue;
				}

				// painting pixel with contribution
				sRGBFloat oldPixel = image->GetPixelImage(xx, yy);
				pixel.R = min(pixel.R, data.params->monteCarloGIRadianceLimit * 2.0f);
				pixel.G = min(pixel.G, data.params->monteCarloGIRadianceLimit * 2.0f);
				pixel.B = min(pixel.B, data.params->monteCarloGIRadianceLimit * 2.0f);

				sRGBFloat newPixel = MCMixColor(output, pixel, oldPixel);

				// depth buffer mix
				float zDepthOld = image->GetPixelZBuffer(xx, yy);
				float zDepth = zDepthOld;

				if (output.monteCarloLoop == 1)
					zDepth = pixelCl.zBuffer;
				else
					zDepth = 1.0f
									 / (1.0f / zDepthOld * (1.0f - 1.0f / output.monteCarloLoop)
											+ 1.0f / pixelCl.zBuffer * (1.0f / output.monteCarloLoop));

				// optional channels mix
				MixChannels(output, pixelCl, image, xx, yy, pixel, data.in->useOptionalImageChannels);

				// alpha mix
				unsigned short oldAlpha = image->GetPixelAlpha(xx, yy);
				unsigned short newAlpha = ushort(float(oldAlpha) * (1.0f - 1.0f / output.monteCarloLoop)
																				 + alpha * (1.0f / output.monteCarloLoop));

				// put pixel to image
				PutMultiPixel(xx, yy, newPixel, newAlpha, color, zDepth, opacity, image.get());

				// noise estimation
				float noise = (newPixel.R - oldPixel.R) * (newPixel.R - oldPixel.R)
											+ (newPixel.G - oldPixel.G) * (newPixel.G - oldPixel.G)
											+ (newPixel.B - oldPixel.B) * (newPixel.B - oldPixel.B);
				noise *= 0.3333f;

				// qDebug() << noise << 0.01f * sqrtf(noise);
				//								noise = 0.01f * sqrtf(noise);

				float sumBrightness = (newPixel.R + newPixel.G + newPixel.B) * 0.333f;
				maxBrightness = max(sumBrightness, maxBrightness);
				minBrightness = min(sumBrightness, minBrightness);

				// handle infinite brightness (can happen with GI)
				if (qIsInf(sumBrightness))
				{
					sumBrightness = 0.0;
					noise = 0.0;
					image->PutPixelImage(xx, yy, sRGBFloat());
				}

				// adjust noise for very bright pixels
				if (sumBrightness > 1.0f) noise /= (sumBrightness * sumBrightness * sumBrightness);

				// update denoiser
				if (data.in->useDenoiser)
				{
					data.denoiser->UpdatePixel(int(xx), int(yy), newPixel, zDepth, noise);
				}

				// accumulate noise statistics
				monteCarloNoiseSum += noise;
				if (noise > maxNoise) maxNoise = noise;

				float previousPixelNoise = data.inOut->pixelNoiseBuffer[xx + yy * data.in->width];
				float newPixelNoise;

				// calculation of noise level per pixel
				if (data.in->useAntiAliasing) // with anti-aliasing
				{
					newPixelNoise =
						0.5 * data.in->noiseFilterFactor * (noise - previousPixelNoise) + previousPixelNoise;
				}
				else // without anti-aliasing
				{
					if (output.monteCarloLoop == 2) // first noise estimation
					{
						newPixelNoise = noise;
					}
					else if (output.monteCarloLoop < data.in->minNumberOfSamples) // accumulating noise
					{
						newPixelNoise = previousPixelNoise + noise;
					}
					else if (output.monteCarloLoop == data.in->minNumberOfSamples) // averaging noise
					{
						newPixelNoise = (previousPixelNoise + noise)
														/ data.in->minNumberOfSamples; // average noise from last n runs
					}
					else // smoothing noise
					{
						newPixelNoise =
							0.5 * data.in->noiseFilterFactor * (noise - previousPixelNoise) + previousPixelNoise;
					}
				}

				// square root of noise because variance is squared value
				float newPixelNoiseSqrt = sqrtf(newPixelNoise);

				// save pixel noise
				data.inOut->pixelNoiseBuffer[xx + yy * data.in->width] = newPixelNoise;
				individualNoiseLevels[x + y * jobWidth] = newPixelNoiseSqrt / (data.in->noiseTarget);

				// update pixel mask
				if (data.in->pixelLevelOptimization
						&& ((data.in->useAntiAliasing
									&& (output.monteCarloLoop > 1 && anitiAliasingDepthFinished))
								|| (!data.in->useAntiAliasing
										&& output.monteCarloLoop > data.in->minNumberOfSamples)))
				{
					// check if actual pixel and neighbors have enough low nose levels
					// it is needed to isolate single high-noise pixels
					bool allNeiighborsLowNoise = true;
					for (int yyOffset = -1; yyOffset <= 1; yyOffset++)
					{
						for (int xxOffset = -1; xxOffset <= 1; xxOffset++)
						{
							int neighborX = int(x) + xxOffset;
							int neighborY = int(y) + yyOffset;
							if (neighborX >= 0 && neighborX < int(jobWidth) && neighborY >= 0
									&& neighborY < int(jobHeight))
							{
								float neighborNoiseLevel = individualNoiseLevels[neighborX + neighborY * jobWidth];
								if (neighborNoiseLevel > data.in->noiseTarget / 100.0f)
								{
									allNeiighborsLowNoise = false;
								}
							}
						}
					}

					if (allNeiighborsLowNoise)
					{
						data.pixelMask->at(xx + yy * data.in->width) = false;
					}
					else
					{
						pixelsToDoCounter++;
					}
				}
				else
				{
					pixelsToDoCounter++;
				}
			}
			// if not MC then just paint pixels
			else
			{
				// painting pixel
				PutMultiPixel(xx, yy, pixel, alpha, color, pixelCl.zBuffer, opacity, image.get());
				if (image->GetImageOptional()->optionalNormalWorld)
					image->PutPixelNormalWorld(xx, yy, clFloat3TosRGBFloat(pixelCl.normalWorld));

				if (data.in->useOptionalImageChannels)
				{
					PutMultiPixelOptional(xx, yy, clFloat3TosRGBFloat(pixelCl.diffuse),
						clFloat3TosRGBFloat(pixelCl.normal), clFloat3TosRGBFloat(pixelCl.specular),
						clFloat3TosRGBFloat(pixelCl.world), clFloat3TosRGBFloat(pixelCl.shadows),
						clFloat3TosRGBFloat(pixelCl.globalIllumination),
						clFloat3TosRGBFloat(pixelCl.ambientOcclusion), sRGBFloat(), image);
				}
			}
		} // next y
	} // next x

	// merge per-tile render statistics into the shared structure; the mutex is
	// needed because tiles are processed concurrently by multiple worker threads
	// and cHistogram is not thread safe
	if (data.in->collectStatistics)
	{
		data.inOut->mutex.lock();
		data.renderData->statistics.totalNumberOfIterations += tileItersSum;
		data.renderData->statistics.numberOfRaymarchings += (int)tileRaymarchings;
		data.renderData->statistics.missedDE += (int)tileMissedDE;
		data.renderData->statistics.numberOfRenderedPixels += (size_t)tileRenderedPixels;
		// merge histograms bin by bin (the last bin is the overflow slot)
		for (int b = 0; b <= tileHistIter.GetSize(); b++)
		{
			data.renderData->statistics.histogramIterations.AddWeighted(b, tileHistIter.GetHist(b));
		}
		for (int b = 0; b <= tileHistStep.GetSize(); b++)
		{
			data.renderData->statistics.histogramStepCount.AddWeighted(b, tileHistStep.GetHist(b));
		}
		data.inOut->mutex.unlock();
	}

	// update pixel mask based on edge detection - initialization for AA
	if (data.in->useAntiAliasing && output.monteCarloLoop == 1 && data.in->pixelLevelOptimization)
	{
		pixelsToDoCounter = 0;
		for (int y = 0; y < int(jobHeight); y++)
		{
			for (int x = 0; x < int(jobWidth); x++)
			{
				float maxR = 0.0;
				float maxG = 0.0;
				float maxB = 0.0;
				float minR = 1e10;
				float minG = 1e10;
				float minB = 1e10;

				// check 5x5 neighborhood
				for (int yy = std::max(y - 2, 0); yy <= min(y + 2, int(jobHeight) - 1); yy++)
				{
					for (int xx = std::max(x - 2, 0); xx <= min(x + 2, int(jobWidth) - 1); xx++)
					{
						int xxx = xx + jobX;
						int yyy = yy + jobY;

						sRGBFloat pixel = image->GetPixelImage(xxx, yyy);
						maxR = max(pixel.R, maxR);
						maxG = max(pixel.G, maxG);
						maxB = max(pixel.B, maxB);

						minR = min(pixel.R, minR);
						minG = min(pixel.G, minG);
						minB = min(pixel.B, minB);
					}
				}

				// calculate edge value as max difference between channels
				float edge = max(max(maxR - minR, maxG - minG), maxB - minB);

				int xxx = x + jobX;
				int yyy = y + jobY;

				maxEdge = max(maxEdge, edge);

				// save edge value as initial pixel noise
				data.inOut->pixelNoiseBuffer[xxx + yyy * data.in->width] = edge;
				if (edge < data.in->noiseTarget / 100.0f)
				{
					data.pixelMask->at(xxx + yyy * data.in->width) = false;
					// maskedPixelsCounter++;
				}
				else
				{
					pixelsToDoCounter++;
				}
			}
		}
	}

	// update statistics about masked pixels
	data.renderData->statistics.maskedPixels =
		double(data.inOut->maskedPixelsCounter) / (data.in->width * data.in->height);

	//					qDebug() << output.monteCarloLoop
	//									 << double(maskedPixelsCounter) / (width * height) * 100.0;

	// denoiser update after each tile
	if (data.in->monteCarlo && data.in->useDenoiser)
	{
		if (output.monteCarloLoop > 2)
		{
			data.inOut->firstBlurcalculated = true;
			data.denoiser->Denoise(jobX, jobY, jobWidth, jobHeight,
				data.params->monteCarloDenoiserPreserveGeometry, image, output.monteCarloLoop);
		}
	}
	//-----------

	// total noise in last rectangle
	if (data.in->monteCarlo)
	{
		float weight = 0.3f;

		float totalNoiseRect;
		if (output.monteCarloLoop == 1) // first run: use max edge or brightness range
		{
			if (data.in->useAntiAliasing)
				totalNoiseRect = weight * maxEdge;
			else
				totalNoiseRect = weight * (maxBrightness - minBrightness) / 3.0;
		}
		else // subsequent runs: combine previous noise and current noise
		{
			totalNoiseRect =
				sqrtf((1.0f - weight) * monteCarloNoiseSum / jobWidth / jobHeight + weight * maxNoise);
		}

		// smoothing noise level for tile
		float previousNoiseLevel =
			data.inOut->noiseTable[output.gridX + output.gridY * (data.in->gridWidth + 1)];
		float smothedNoiseLevel =
			(output.monteCarloLoop == 1)
				? totalNoiseRect
				: previousNoiseLevel + (totalNoiseRect - previousNoiseLevel) * data.in->noiseFilterFactor;
		// smothedNoiseLevel = totalNoiseRect;

		// save smothed noise level for tile
		data.inOut->noiseTable[output.gridX + output.gridY * (data.in->gridWidth + 1)] =
			smothedNoiseLevel;

		// disable tile when done
		if ((data.inOut->noiseTable[output.gridX + output.gridY * (data.in->gridWidth + 1)]
						< data.in->noiseTarget / 100.0f
					&& output.monteCarloLoop > data.in->minNumberOfSamples && anitiAliasingDepthFinished)
				|| pixelsToDoCounter == 0)
		{
			data.scheduler->DisableTile(output.tileIndex);
			data.inOut->doneMCpixels += jobWidth * jobHeight;
			data.inOut->doneMC = double(data.inOut->doneMCpixels) / double(data.in->numberOfPixels);
			data.renderData->statistics.tilesDone +=
				(double)jobWidth * jobHeight / (data.in->width * data.in->height);
		}

		// save last monte carlo loop
		data.inOut->lastMonteCarloLoop = output.monteCarloLoop; // needed for progress bar

		if (data.inOut->lastMonteCarloLoop == 1)
			data.renderData->statistics.numberOfRenderedPixels += jobHeight * jobWidth;
		data.renderData->statistics.totalNumberOfDOFRepeats += jobWidth * jobHeight;

		// save rendered tile data for visualization
		data.inOut->mutex.lock();
		data.inOut->listOfRenderedTilesData.append(
			sRenderedTileData(jobX, jobY, jobWidth, jobHeight, smothedNoiseLevel, individualNoiseLevels));
		data.inOut->mutex.unlock();

	} // endif montecarlo
	else // not montecarlo
	{
		data.inOut->mutex.lock();
		data.inOut->listOfRenderedTilesData.append(
			sRenderedTileData(jobX, jobY, jobWidth, jobHeight, 0.0, std::vector<float>()));
		data.inOut->mutex.unlock();
	}

	// save rendered rectangle for image update
	data.inOut->mutex.lock();
	data.inOut->lastRenderedRects.append(SizedRectangle(jobX, jobY, jobWidth, jobHeight));
	data.inOut->mutex.unlock();

	// FIXME
	//	if (!*data.stopRequest && data.inOut->tilesRenderedCounter > data.in->sequenceSize / 10)
	//		emit signalSmallPartRendered(data.pureRenderingTime->elapsed() / 1000.0);

	// process events for server to avoid freezing
	if (gNetRender->IsServer())
	{
		gApplication->processEvents();
	}
}

// mix optional channels
void cOpenClEngineRenderFractal::MixChannels(
	const cOpenCLWorkerOutputQueue::sClSingleOutput &output, const sClPixel &pixelCl,
	std::shared_ptr<cImage> image, quint64 xx, quint64 yy, const sRGBFloat &pixel,
	bool useOptionalChannels)
{
	sRGBFloat normalWorld;
	sRGBFloat globalIlluminationOut;
	sRGBFloat ambientOcclusionOut;
	sRGBFloat notDenoisedOut;
	sRGBFloat colorOut;
	sRGBFloat normalOut;
	sRGBFloat specularOut;
	sRGBFloat shadowsOut;

	if (output.monteCarloLoop == 1) // first sample: just write values
	{
		normalWorld = sRGBFloat(pixelCl.normalWorld.s0, pixelCl.normalWorld.s1, pixelCl.normalWorld.s2);

		if (image->GetImageOptional()->optionalNormalWorld)
			normalWorld = clFloat3TosRGBFloat(pixelCl.normalWorld);
		if (image->GetImageOptional()->optionalGlobalIlluination)
			globalIlluminationOut = clFloat3TosRGBFloat(pixelCl.globalIllumination);
		if (image->GetImageOptional()->optionalAmbientOcclusion)
			ambientOcclusionOut = clFloat3TosRGBFloat(pixelCl.ambientOcclusion);
		if (image->GetImageOptional()->optionalNotDenoised) notDenoisedOut = pixel;
		if (image->GetImageOptional()->optionalDiffuse) colorOut = clFloat3TosRGBFloat(pixelCl.diffuse);
		if (image->GetImageOptional()->optionalNormal) normalOut = clFloat3TosRGBFloat(pixelCl.normal);
		if (image->GetImageOptional()->optionalSpecular)
			specularOut = clFloat3TosRGBFloat(pixelCl.specular);
		if (image->GetImageOptional()->optionalShadows)
			shadowsOut = clFloat3TosRGBFloat(pixelCl.shadows);
	}
	else // subsequent samples: mix with old values
	{
		float k1 = (1.0f - 1.0f / output.monteCarloLoop);
		float k2 = 1.0f / output.monteCarloLoop;

		// mixing optional channels: world normal
		if (image->GetImageOptional()->optionalNormalWorld)
		{
			sRGBFloat normalNew =
				sRGBFloat(pixelCl.normalWorld.s0, pixelCl.normalWorld.s1, pixelCl.normalWorld.s2);

			sRGBFloat nornalOld = image->GetPixelNormalWorld(xx, yy);

			normalWorld.R = nornalOld.R * k1 + normalNew.R * k2;
			normalWorld.G = nornalOld.G * k1 + normalNew.G * k2;
			normalWorld.B = nornalOld.B * k1 + normalNew.B * k2;
		}

		// mixing optional channels: global illumination
		if (image->GetImageOptional()->optionalGlobalIlluination)
		{
			sRGBFloat globalIlluminationOutOld = image->GetPixelGlobalIllumination(xx, yy);

			globalIlluminationOut.R =
				globalIlluminationOutOld.R * k1 + pixelCl.globalIllumination.s0 * k2;
			globalIlluminationOut.G =
				globalIlluminationOutOld.G * k1 + pixelCl.globalIllumination.s1 * k2;
			globalIlluminationOut.B =
				globalIlluminationOutOld.B * k1 + pixelCl.globalIllumination.s2 * k2;
		}

		// mixing optional channels: ambient occlusion
		if (image->GetImageOptional()->optionalAmbientOcclusion)
		{
			sRGBFloat ambientOcclusionOutOld = image->GetPixelAmbientOcclusion(xx, yy);

			ambientOcclusionOut.R = ambientOcclusionOutOld.R * k1 + pixelCl.ambientOcclusion.s0 * k2;
			ambientOcclusionOut.G = ambientOcclusionOutOld.G * k1 + pixelCl.ambientOcclusion.s1 * k2;
			ambientOcclusionOut.B = ambientOcclusionOutOld.B * k1 + pixelCl.ambientOcclusion.s2 * k2;
		}

		// mixing optional channels: not denoised
		if (image->GetImageOptional()->optionalNotDenoised)
		{
			sRGBFloat notDenoisedOutOld = image->GetPixelNotDenoised(xx, yy);

			notDenoisedOut.R = notDenoisedOutOld.R * k1 + pixel.R * k2;
			notDenoisedOut.G = notDenoisedOutOld.G * k1 + pixel.G * k2;
			notDenoisedOut.B = notDenoisedOutOld.B * k1 + pixel.B * k2;
		}

		// mixing optional channels: diffuse, normal, specular, shadows

		if (image->GetImageOptional()->optionalDiffuse)
		{
			sRGBFloat colorOld = image->GetPixelDiffuse(xx, yy);

			colorOut.R = colorOld.R * k1 + pixelCl.diffuse.s0 * k2;
			colorOut.G = colorOld.G * k1 + pixelCl.diffuse.s1 * k2;
			colorOut.B = colorOld.B * k1 + pixelCl.diffuse.s2 * k2;
		}

		if (image->GetImageOptional()->optionalNormal)
		{
			sRGBFloat normalOld = image->GetPixelNormal(xx, yy);

			normalOut.R = normalOld.R * k1 + pixelCl.normal.s0 * k2;
			normalOut.G = normalOld.G * k1 + pixelCl.normal.s1 * k2;
			normalOut.B = normalOld.B * k1 + pixelCl.normal.s2 * k2;
		}

		if (image->GetImageOptional()->optionalSpecular)
		{
			sRGBFloat specularOld = image->GetPixelSpecular(xx, yy);

			specularOut.R = specularOld.R * k1 + pixelCl.specular.s0 * k2;
			specularOut.G = specularOld.G * k1 + pixelCl.specular.s1 * k2;
			specularOut.B = specularOld.B * k1 + pixelCl.specular.s2 * k2;
		}

		if (image->GetImageOptional()->optionalShadows)
		{
			sRGBFloat shadowsOld = image->GetPixelShadows(xx, yy);

			shadowsOut.R = shadowsOld.R * k1 + pixelCl.shadows.s0 * k2;
			shadowsOut.G = shadowsOld.G * k1 + pixelCl.shadows.s1 * k2;
			shadowsOut.B = shadowsOld.B * k1 + pixelCl.shadows.s2 * k2;
		}
	}

	if (image->GetImageOptional()->optionalNormalWorld)
		image->PutPixelNormalWorld(xx, yy, normalWorld);

	// put optional channels to image
	if (useOptionalChannels)
	{
		PutMultiPixelOptional(xx, yy, colorOut, normalOut, specularOut, normalWorld, shadowsOut,
			globalIlluminationOut, ambientOcclusionOut, notDenoisedOut, image);
	}
}

// Multi-threaded version of OpenCL render function
bool cOpenClEngineRenderFractal::RenderMulti(
	std::shared_ptr<cImage> image, bool *stopRequest, sRenderData *renderData)
{
	WriteLog(QString("Starting RenderMulti()"), 2);

	bool finallResult = true; // true if rendering was compiled successfully

	if (*stopRequest) return false;

	if (programsLoaded)
	{
		// The image resolution determines the total amount of work
		quint64 width = image->GetWidth();
		quint64 height = image->GetHeight();

		// reset progress data
		cProgressText progressText;
		progressText.ResetTimer();

		// initialize status bar
		emit updateProgressAndStatus(
			tr("OpenCl - rendering image (workgroup %1 pixels)").arg(optimalJob.workGroupSize),
			progressText.getText(0.0), 0.0);
		gApplication->processEvents(); // needed to process events to quit threads

		// timer for rereshing progress bar
		QElapsedTimer progressRefreshTimer;
		progressRefreshTimer.start();

		// timer for refreshing image
		QElapsedTimer timerImageRefresh;
		timerImageRefresh.start();
		int lastRefreshTime = 1;

		// calculation of tile grid size
		quint64 numberOfPixels = width * height;
		quint64 gridWidth = width / optimalJob.stepSizeX;
		quint64 gridHeight = height / optimalJob.stepSizeY;

		WriteLog(QString("Setting grid size to %1 x %2").arg(gridWidth).arg(gridHeight), 2);

		sConcurentTileProcessSharedData tileSharedData; // shared data between threads

		// preparation of table for noise statistics used in MC method
		const quint64 noiseTableSize = (gridWidth + 1) * (gridHeight + 1);
		tileSharedData.noiseTable.resize(noiseTableSize);
		for (quint64 i = 0; i < noiseTableSize; i++)
		{
			tileSharedData.noiseTable[i] = 0.0;
		}

		// maximum count of rendering loop
		int numberOfSamples = 1;
		int minNumberOfSamples = constantInBuffer->params.DOFMinSamples;
		float noiseTarget = constantInBuffer->params.DOFMaxNoise;
		if (monteCarlo)
		{
			numberOfSamples = constantInBuffer->params.DOFSamples;
		}

		int antiAliasingDepth = 0;
		bool useAntiAliasing = constantInBuffer->params.antialiasingEnabled
													 && renderEngineMode == clRenderEngineTypeFull
													 && !constantInBuffer->params.DOFMonteCarlo;

		bool useDenoiser = monteCarlo && constantInBuffer->params.monteCarloDenoiserEnable
											 && !useAntiAliasing && renderEngineMode == clRenderEngineTypeFull;

		// anti-aliasing sample number table
		QVector<int> aaSampleNumberTable;
		if (useAntiAliasing)
		{
			antiAliasingDepth = constantInBuffer->params.antialiasingOclDepth + 1;
			aaSampleNumberTable.append(5);
			aaSampleNumberTable.append(9);
			aaSampleNumberTable.append(45);
			aaSampleNumberTable.append(81);
			aaSampleNumberTable.append(405);
			aaSampleNumberTable.append(729);
			numberOfSamples = aaSampleNumberTable.at(constantInBuffer->params.antialiasingOclDepth);
			if (constantInBuffer->params.antialiasingAdaptive)
			{
				minNumberOfSamples = 0;
				noiseTarget = min(4.0 * 100.0 / numberOfSamples, 50.0);
			}
			else
			{
				minNumberOfSamples = numberOfSamples;
			}
		}

		// counters for MC statistins
		tileSharedData.doneMC = 0.0;
		tileSharedData.doneMCpixels = 0;

		// calculation of tile sequence (growing ellipse)
		QList<QPoint> tileSequence = calculateOptimalTileSequence(gridWidth + 1, gridHeight + 1);

		// writing all inOut to OpenCL queue
		if (!WriteBuffersToQueue()) throw;

		// writing background texture data to OpenCL queue
		if (renderEngineMode != clRenderEngineTypeFast)
		{
			if (!PrepareBufferForBackground(renderData)) throw;
		}

		// number of openCL workers equals to number of selected OpenCL devices
		int numberOfOpenCLWorkers = hardware->getEnabledDevices().size();

		// prepare list of threads
		QList<std::shared_ptr<QThread>> threads;
		// prepare list of workers
		QList<std::shared_ptr<cOpenClWorkerThread>> workers;

		// create scheduler
		std::shared_ptr<cOpenClScheduler> scheduler(new cOpenClScheduler(&tileSequence));
		// create output FIFO buffer
		std::shared_ptr<cOpenCLWorkerOutputQueue> outputQueue(new cOpenCLWorkerOutputQueue);

		// create denoiser
		std::shared_ptr<cDenoiser> denoiser(new cDenoiser(
			width, height, cDenoiser::enumStrength(constantInBuffer->params.monteCarloDenoiserStrength)));

		// pixel mask for pixel-level optimization with monte carlo
		if (monteCarlo)
		{
			tileSharedData.pixelNoiseBuffer.resize(width * height);
			pixelMask.resize(width * height);
			tileSharedData.donePixelsMask.resize(width * height);

			std::fill(pixelMask.begin(), pixelMask.end(), true);
			std::fill(
				tileSharedData.pixelNoiseBuffer.begin(), tileSharedData.pixelNoiseBuffer.end(), 0.0);
		}
		else
		{
			tileSharedData.pixelNoiseBuffer.clear();
			pixelMask.clear();
		}

		bool pixelLevelOptimization =
			constantInBuffer->params.monteCarloPixelLevelOptimization || useAntiAliasing;

		// chebykoh 1m:31s
		// josles 47s
		// grid 44s

		tileSharedData.firstBlurcalculated = false;
		bool autoRefreshBlurResetDone = false;

		// allocate denoiser memory
		if (useDenoiser)
		{
			denoiser->AllocMem();
		}

		// initializing and starting of all workers

		WriteLog(QString("Creating threads for OpenCL workers"), 2);
		CreateThreadsForOpenCLWorkers(numberOfOpenCLWorkers, scheduler, width, height, outputQueue,
			numberOfSamples, antiAliasingDepth, threads, workers, stopRequest);

		// while loop continue condition
		bool continueWhileLoop = false;

		// counters for MC statistics
		tileSharedData.pixelsRendered = 0; // number of
		tileSharedData.lastMonteCarloLoop = 1;

		tileSharedData.maskedPixelsCounter = 0;

		// noise filter factor for MC calculated as function of number of samples
		double noiseFilterFactor = min(1.0 / sqrt(numberOfSamples), 0.5);

		// preparing input data for tile processing
		sConcurentTileProcessInputData tileInputData;
		tileInputData.useAntiAliasing = useAntiAliasing;
		tileInputData.pixelLevelOptimization = pixelLevelOptimization;
		tileInputData.useDenoiser = useDenoiser;
		tileInputData.monteCarlo = monteCarlo;
		tileInputData.useOptionalImageChannels = useOptionalImageChannels;
		// per-pixel render statistics are produced only by the full engine (the
		// RayMarching function in ray_recursion.cl); other engines leave the
		// stats fields of sClPixel undefined and they must not be read
		tileInputData.collectStatistics =
			renderEngineMode == clRenderEngineTypeFull && !distanceMode && !meshExportMode;
		tileInputData.minNumberOfSamples = minNumberOfSamples;
		tileInputData.outputIndex = outputIndex;
		tileInputData.noiseTarget = noiseTarget;
		tileInputData.noiseFilterFactor = noiseFilterFactor;
		tileInputData.width = width;
		tileInputData.height = height;
		tileInputData.gridWidth = gridWidth;
		tileInputData.gridHeight = gridHeight;
		tileInputData.numberOfPixels = numberOfPixels;
		tileInputData.aaSampleNumberTable = aaSampleNumberTable;
		tileInputData.optimalJob = &optimalJob;

		tileSharedData.tilesRenderedCounter = 0;
		QElapsedTimer pureRenderingTime;
		pureRenderingTime.start();

		// periodic saving of the image rendered so far
		QElapsedTimer timerAutosave;
		timerAutosave.start();

		// main image inOut collection loop
		WriteLog(QString("Starting main rendering loop"), 2);
		do
		{
			// repeat loop until there is something in output queue
			int queueCounter = 0;

			// collect all outputs from queue
			QList<sConcurentTileProcess> collectedOuputs;

			// limit queue size to 100 because CPU could be too slow to process all tiles
			while (!outputQueue->isEmpty() && queueCounter < 100)
			{
				queueCounter++;

				sConcurentTileProcess itemToProcess;
				// getting image inOut from queue
				itemToProcess.tile = outputQueue->GetFromQueue();

				if (scheduler->IsTileEnabled(itemToProcess.tile.tileIndex))
				{
					itemToProcess.inOut = &tileSharedData;
					itemToProcess.in = &tileInputData;
					itemToProcess.image = image;
					itemToProcess.scheduler = scheduler;
					itemToProcess.denoiser = denoiser;
					itemToProcess.renderData = renderData;
					itemToProcess.params = &constantInBuffer->params;
					itemToProcess.pixelMask = &pixelMask;

					collectedOuputs.append(itemToProcess);
				}
			}

			// processing collected tiles in parallel
			if (collectedOuputs.size() > 0)
			{
				// count kept for local debugging; blockingMap processes the whole container
				[[maybe_unused]] int numberOfTilesToProcess = collectedOuputs.size();

				QtConcurrent::blockingMap(collectedOuputs, ConcurentProcessTile);

				emit signalSmallPartRendered(pureRenderingTime.elapsed() / 1000.0);
			}

			// refreshing progress bar and statistics (not more than once per 100ms)
			if (tileSharedData.lastRenderedRects.size() > 0 && progressRefreshTimer.elapsed() > 100)
			{
				double percentDone;
				if (!monteCarlo)
				{
					percentDone = double(tileSharedData.pixelsRendered) / numberOfPixels;
				}
				else
				{
					percentDone = double(tileSharedData.pixelsRendered) / numberOfPixels / numberOfSamples;

					percentDone = percentDone * (1.0 - tileSharedData.doneMC) + tileSharedData.doneMC;

					double maskedPixelsPerc =
						min(1.0, double(tileSharedData.maskedPixelsCounter) / (width * height));
					percentDone = percentDone * (1.0 - maskedPixelsPerc) + maskedPixelsPerc;
				}
				emit updateProgressAndStatus(
					tr("OpenCl - rendering image"), progressText.getText(percentDone), percentDone);

				float totalNoise = 0.0;
				for (quint64 i = 0; i < noiseTableSize; i++)
				{
					totalNoise += tileSharedData.noiseTable[i];
				}
				totalNoise /= noiseTableSize;
				renderData->statistics.totalNoise = totalNoise * width * height;
				// time is needed by iterations-per-second statistic (CPU renderer sets it
				// from progress timer, here the pure rendering timer is used)
				renderData->statistics.time = pureRenderingTime.elapsed() / 1000.0;

				emit updateStatistics(renderData->statistics);

				progressRefreshTimer.restart();
			}

			// refreshing image (refreshing period depends on refreshing speed)
			if (tileSharedData.lastRenderedRects.size() > 0
					&& timerImageRefresh.nsecsElapsed() > lastRefreshTime * 1000)
			{
				lastRefreshTime = PeriodicRefreshOfTiles(lastRefreshTime, timerImageRefresh, image,
					tileSharedData.lastRenderedRects, tileSharedData.listOfRenderedTilesData);
				if (tileSharedData.firstBlurcalculated & !autoRefreshBlurResetDone)
				{
					lastRefreshTime = 0;
					autoRefreshBlurResetDone = true;
				}
			}

			// periodic saving of the image rendered so far. Tiles are written to the image only by
			// blockingMap() above in this thread, so the image is not modified while it is saved
			if (renderData->configuration.UseAutosave() && !*stopRequest
					&& timerAutosave.elapsed() > renderData->configuration.GetAutosaveInterval())
			{
				// compile tiles rendered since the last refresh (they stay in the list for the refresh)
				image->NullPostEffect(&tileSharedData.lastRenderedRects);
				image->CompileImage(&tileSharedData.lastRenderedRects);
				QString fileName = renderData->configuration.GetAutosaveFileName();
				SaveImage(fileName,
					ImageFileSave::enumImageFileType(renderData->configuration.GetAutosaveFileType()), image,
					nullptr);
				WriteLog(QString("Intermediate image saved to ") + fileName, 1);
				timerAutosave.restart();
			}

			// processing application events
			gApplication->processEvents();

			// waiting 10ms to reduce CPU usage by main thread (no impact on rendering speed)
			Wait(10);

			// checking if continue do-while loop
			continueWhileLoop = false;
			for (int d = 0; d < numberOfOpenCLWorkers; d++)
			{
				if (threads[d]->isRunning())
				{
					continueWhileLoop = true;
				}
				else
				{
					WriteLog(QString("Thread ") + QString::number(d) + " finished", 2);
					if (!workers[d]->wasFishedWithSuccess()) finallResult = false;
				}
			}
			if (!outputQueue->isEmpty()) continueWhileLoop = true;
		} while (continueWhileLoop);

		// emit the finall statistics state (the periodic refresh might have been
		// skipped between processing of the last tile and the end of rendering)
		renderData->statistics.time = pureRenderingTime.elapsed() / 1000.0;
		emit updateStatistics(renderData->statistics);

		// finall refresh of image
		if (tileSharedData.lastRenderedRects.size() > 0)
		{
			FinallRefreshOfImage(tileSharedData.lastRenderedRects, image);
		}

		emit updateProgressAndStatus(
			tr("OpenCL - rendering image finished"), progressText.getText(1.0), 1.0);
	}
	else
	{
		finallResult = false;
	}

	if (image->IsPreview())
	{
		emit sendRenderedTilesList(QList<sRenderedTileData>());
		updateImage();
	}

	gApplication->processEvents(); // needed to process events to quit threads

	WriteLog(QString("OpenCL rendering done"), 2);
	return finallResult;
}

QList<QPoint> cOpenClEngineRenderFractal::calculateOptimalTileSequence(
	int gridWidth, int gridHeight)
{
	QList<QPoint> tiles;
	for (int i = 0; i < gridWidth * gridHeight; i++)
	{
		tiles.append(QPoint(i % gridWidth, i / gridWidth));
	}
	std::stable_sort(tiles.begin(), tiles.end(),
		std::bind(cOpenClEngineRenderFractal::sortByCenterDistanceAsc, std::placeholders::_1,
			std::placeholders::_2, gridWidth, gridHeight));
	return tiles;
}

// sorting function for tile sequence - from center to border
bool cOpenClEngineRenderFractal::sortByCenterDistanceAsc(
	const QPoint &v1, const QPoint &v2, int gridWidth, int gridHeight)
{
	// calculate corrected center distance
	QPoint center;
	center.setX((gridWidth - 1) / 2);
	center.setY((gridHeight - 1) / 2);
	QPoint cV1 = center - v1;
	cV1.setX(cV1.x() * gridHeight / gridWidth);
	QPoint cV2 = center - v2;
	cV2.setX(cV2.x() * gridHeight / gridWidth);
	// calculate squared distances
	float dist2V1 = cV1.x() * cV1.x() + cV1.y() * cV1.y();
	float dist2V2 = cV2.x() * cV2.x() + cV2.y() * cV2.y();
	// compare distances
	if (!qFuzzyCompare(dist2V1, dist2V2)) return dist2V1 < dist2V2;
	// order tiles with same distsance clockwise
	int quartV1 = cV1.x() > 0.0f ? (cV1.y() > 0.0f ? 1 : 0) : (cV1.y() > 0.0f ? 2 : 3);
	int quartV2 = cV2.x() > 0.0f ? (cV2.y() > 0.0f ? 1 : 0) : (cV2.y() > 0.0f ? 2 : 3);
	if (quartV1 != quartV2) return quartV1 < quartV2;
	return quartV1 < 2 ? v1.y() > v2.y() : v1.y() < v2.y();
}

// convert string with underscores to camel case
QString cOpenClEngineRenderFractal::toCamelCase(const QString &s)
{
	// known names with upper case letters
	QStringList upperCaseLookup({"Vs", "Kifs", "De", "Xy", "Xyz", "Cxyz", "Vcl", "Chs", "Difs"});
#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
	QStringList parts = s.split('_', QString::SkipEmptyParts);
#else
	QStringList parts = s.split('_', Qt::SkipEmptyParts);
#endif
	for (int i = 0; i < parts.size(); ++i)
	{
		parts[i].replace(0, 1, parts[i][0].toUpper());

		// rewrite to known capital names in iteration function names
		if (upperCaseLookup.contains(parts[i]))
		{
			parts[i] = parts[i].toUpper();
		}
	}
	return parts.join("");
}

// assign additional kernel parameters specific for fractal rendering
bool cOpenClEngineRenderFractal::AssignParametersToKernelAdditional(
	uint argIterator, int deviceIndex)
{
	WriteLog(QString("Assigning kernel parameters"), 3);

	int err = clKernels.at(deviceIndex)
							->setArg(argIterator++, *inCLBuffer[deviceIndex]); // input data in global memory
	if (!checkErr(err, "kernel->setArg(1, *inCLBuffer)"))
	{
		emit EmitErrorMessage(
			QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("input inOut")),
			cErrorMessage::errorMessage, nullptr);
		return false;
	}

	if (!meshExportMode && !distanceMode && renderEngineMode == clRenderEngineTypeFull)
	{
		err =
			clKernels.at(deviceIndex)
				->setArg(argIterator++, *inCLTextureBuffer[deviceIndex]); // input inOut in global memory
		if (!checkErr(err, "kernel->setArg(1, *inCLTextureBuffer)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("input texture data")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	err = clKernels.at(deviceIndex)
					->setArg(argIterator++,
						*inCLConstBuffer[deviceIndex]); // input inOut in constant memory (faster than global)
	if (!checkErr(err, "kernel->setArg(2, *inCLConstBuffer)"))
	{
		emit EmitErrorMessage(
			QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("constant inOut")),
			cErrorMessage::errorMessage, nullptr);
		return false;
	}

	if (meshExportMode)
	{
		err = clKernels.at(deviceIndex)
						->setArg(argIterator++,
							*inCLConstMeshExportBuffer[deviceIndex]); // input inOut in constant memory (faster
																												// than global)
		if (!checkErr(err, "kernel->setArg(3, *inCLConstMeshExportBuffer)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("constant mesh inOut")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	if (renderEngineMode != clRenderEngineTypeFast && !meshExportMode && !distanceMode)
	{
		err =
			clKernels.at(deviceIndex)
				->setArg(argIterator++,
					*backgroundImage2D[deviceIndex]); // input data in constant memory (faster than global)
		if (!checkErr(err, "kernel->setArg(3, *backgroundImage2D)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("background image")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	if (renderEngineMode != clRenderEngineTypeFast && !meshExportMode && !distanceMode)
	{
		err = clKernels.at(deviceIndex)
						->setArg(argIterator++,
							*inCLPerlinNoiseSeedsBuffer[deviceIndex]); // input inOut for perlin noise seeds
		if (!checkErr(err, "kernel->setArg(4, *inCLPerlinNoiseSeedsBuffer)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("perlin noise seeds")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	if (!meshExportMode && !distanceMode)
	{
		err = clKernels.at(deviceIndex)->setArg(argIterator++, std::rand()); // random seed
		if (!checkErr(err, "kernel->setArg(4, initRandomSeed)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot set OpenCL argument for %1").arg(QObject::tr("random seed")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	if (distanceMode)
	{
		if (GetDoublePrecision())
			err = clKernels.at(deviceIndex)->setArg(argIterator++, pointToCalculateDistanceDouble);
		else
			err = clKernels.at(deviceIndex)->setArg(argIterator++, pointToCalculateDistance);
		if (!checkErr(err, "kernel->setArg(4, pointToCalculateDistance)"))
		{
			emit EmitErrorMessage(QObject::tr("Cannot set OpenCL argument for %1")
															.arg(QObject::tr("pointToCalculateDistance")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	return true;
}

// write all buffers to OpenCL queue
bool cOpenClEngineRenderFractal::WriteBuffersToQueue()
{
	cOpenClEngine::WriteBuffersToQueue();
	cl_int err = 0;

	for (int d = 0; d < hardware->getEnabledDevices().size(); d++)
	{
		WriteLog(QString("Writing OpenCL input buffer"), 2);
		err = clQueues.at(d)->enqueueWriteBuffer(
			*inCLBuffer[d], CL_TRUE, 0, inBuffer.size(), inBuffer.data());
		if (!checkErr(err, "CommandQueue::enqueueWriteBuffer(inCLBuffer)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot enqueue writing OpenCL %1").arg(QObject::tr("input buffers")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}

		err = clQueues.at(d)->finish();
		if (!checkErr(err, "CommandQueue::finish() - inCLBuffer"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot finish writing OpenCL %1").arg(QObject::tr("input buffers")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}

		if (renderEngineMode == clRenderEngineTypeFull && !distanceMode)
		{
			WriteLog(QString("Writing OpenCL texture buffer"), 2);

			err = clQueues.at(d)->enqueueWriteBuffer(
				*inCLTextureBuffer[d], CL_TRUE, 0, inTextureBuffer.size(), inTextureBuffer.data());
			if (!checkErr(err, "CommandQueue::enqueueWriteBuffer(inCLTextureBuffer)"))
			{
				emit EmitErrorMessage(
					QObject::tr("Cannot enqueue writing OpenCL %1").arg(QObject::tr("input texture buffers")),
					cErrorMessage::errorMessage, nullptr);
				return false;
			}

			err = clQueues.at(d)->finish();
			if (!checkErr(err, "CommandQueue::finish() - inCLTextureBuffer"))
			{
				emit EmitErrorMessage(
					QObject::tr("Cannot finish writing OpenCL %1").arg(QObject::tr("input texture buffers")),
					cErrorMessage::errorMessage, nullptr);
				return false;
			}

			if (!meshExportMode)
			{
				WriteLog(QString("Writing OpenCL perlin noise buffer"), 2);
				err = clQueues.at(d)->enqueueWriteBuffer(*inCLPerlinNoiseSeedsBuffer[d], CL_TRUE, 0,
					perlinNoiseSeeds.size() * sizeof(cl_uchar), perlinNoiseSeeds.data());
				if (!checkErr(err, "CommandQueue::enqueueWriteBuffer(inCLPerlinNoiseSeedsBuffer)"))
				{
					emit EmitErrorMessage(
						QObject::tr("Cannot enqueue writing OpenCL %1").arg(QObject::tr("perlin noise seeds")),
						cErrorMessage::errorMessage, nullptr);
					return false;
				}

				err = clQueues.at(d)->finish();
				if (!checkErr(err, "CommandQueue::finish() - inCLPerlinNoiseSeedsBuffer"))
				{
					emit EmitErrorMessage(
						QObject::tr("Cannot finish writing OpenCL %1").arg(QObject::tr("perlin noise seeds")),
						cErrorMessage::errorMessage, nullptr);
					return false;
				}
			}
		}

		WriteLog(QString("Writing OpenCL constant buffer"), 2);
		const size_t constantBufferSize =
			GetDoublePrecision() ? sizeof(sClInConstantsD) : sizeof(sClInConstants);
		void *constantBufferData =
			GetDoublePrecision() ? static_cast<void *>(constantInBufferD.get())
													 : static_cast<void *>(constantInBuffer.get());
		err = clQueues.at(d)->enqueueWriteBuffer(*inCLConstBuffer[d].get(), CL_TRUE, 0,
			constantBufferSize, constantBufferData);
		if (!checkErr(err, "CommandQueue::enqueueWriteBuffer(inCLConstBuffer)"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot enqueue writing OpenCL %1").arg(QObject::tr("constant buffers")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}

		err = clQueues.at(d)->finish();
		if (!checkErr(err, "CommandQueue::finish() - inCLConstBuffer"))
		{
			emit EmitErrorMessage(
				QObject::tr("Cannot finish writing OpenCL %1").arg(QObject::tr("constant buffers")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	if (meshExportMode)
	{
		WriteLog(QString("Writing OpenCL mesh constant buffer"), 2);
		const size_t meshExportBufferSize =
			GetDoublePrecision() ? sizeof(sClMeshExportD) : sizeof(sClMeshExport);
		void *meshExportBufferData =
			GetDoublePrecision() ? static_cast<void *>(constantInMeshExportBufferD.get())
												 : static_cast<void *>(constantInMeshExportBuffer.get());
		err = clQueues.at(0)->enqueueWriteBuffer(*inCLConstMeshExportBuffer[0].get(), CL_TRUE, 0,
			meshExportBufferSize, meshExportBufferData);
		if (!checkErr(err, "CommandQueue::enqueueWriteBuffer(inCLConstMeshExportBuffer)"))
		{
			emit EmitErrorMessage(QObject::tr("Cannot enqueue writing OpenCL %1")
															.arg(QObject::tr("constant mesh export buffers")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}

		err = clQueues.at(0)->finish();
		if (!checkErr(err, "CommandQueue::finish() - inCLConstMeshExportBuffer"))
		{
			emit EmitErrorMessage(QObject::tr("Cannot finish writing OpenCL %1")
															.arg(QObject::tr("constant mesh export buffers")),
				cErrorMessage::errorMessage, nullptr);
			return false;
		}
	}

	return true;
}

// process queue used by Mesh Export
bool cOpenClEngineRenderFractal::ProcessQueue(
	quint64 jobX, quint64 jobY, quint64 pixelsLeftX, quint64 pixelsLeftY)
{
	WriteLog(QString("Processing OpenCL queue"), 3);
	quint64 stepSizeX = optimalJob.stepSizeX;
	if (pixelsLeftX < stepSizeX) stepSizeX = pixelsLeftX;
	quint64 stepSizeY = optimalJob.stepSizeY;
	if (pixelsLeftY < stepSizeY) stepSizeY = pixelsLeftY;

	// optimalJob.stepSize = stepSize;
	cl_int err = clQueues.at(0)->enqueueNDRangeKernel(
		*clKernels.at(0), cl::NDRange(jobX, jobY), cl::NDRange(stepSizeX, stepSizeY), cl::NullRange);
	if (!checkErr(err, "CommandQueue::enqueueNDRangeKernel()"))
	{
		emit EmitErrorMessage(
			QObject::tr("Cannot enqueue OpenCL rendering jobs"), cErrorMessage::errorMessage, nullptr);
		return false;
	}

	return true;
}

// read all buffers from OpenCL queue
bool cOpenClEngineRenderFractal::ReadBuffersFromQueue()
{
	WriteLog(QString("Reading OpenCL buffers"), 3);
	for (int d = 0; d < hardware->getEnabledDevices().size(); d++)
	{
		if (d > 0 && (meshExportMode || distanceMode)) break;
		if (!cOpenClEngine::ReadBuffersFromQueue(d)) return false;
	}
	return true;
}

// calculate needed memory for rendering
size_t cOpenClEngineRenderFractal::CalcNeededMemory()
{
	if (!meshExportMode)
	{
		quint64 mem1 = optimalJob.sizeOfPixel * optimalJob.stepSize;
		quint64 mem2 = dynamicData->GetData().size();
		return max(mem1, mem2);
	}
	else
	{
		size_t mem = 0; // TODO calculation of amout of needed memory
		return mem;
	}
}

// prepare buffer for background image
bool cOpenClEngineRenderFractal::PrepareBufferForBackground(sRenderData *renderData)
{
	// buffer for background image
	WriteLog(QString("Preparing buffer for background"), 3);

	quint64 texWidth = renderData->textures.backgroundTexture.Width();
	quint64 texHeight = renderData->textures.backgroundTexture.Height();

	backgroundImageBuffer.resize(texWidth * texHeight);
	quint64 backgroundImage2DWidth = texWidth;
	quint64 backgroundImage2DHeight = texHeight;

	for (quint64 y = 0; y < texHeight; y++)
	{
		for (quint64 x = 0; x < texWidth; x++)
		{
			sRGBFloat pixel = renderData->textures.backgroundTexture.FastPixel(x, y);
			backgroundImageBuffer[x + y * texWidth].s[0] = pixel.R;
			backgroundImageBuffer[x + y * texWidth].s[1] = pixel.G;
			backgroundImageBuffer[x + y * texWidth].s[2] = pixel.B;
			backgroundImageBuffer[x + y * texWidth].s[3] = 1.0f;
		}
	}

	// create OpenCL image2D for background for each device
	for (int d = 0; d < hardware->getEnabledDevices().size(); d++)
	{
		cl_int err;
		backgroundImage2D.append(std::shared_ptr<cl::Image2D>(
			new cl::Image2D(*hardware->getContext(d), CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
				cl::ImageFormat(CL_RGBA, CL_FLOAT), backgroundImage2DWidth, backgroundImage2DHeight,
				backgroundImage2DWidth * sizeof(cl_float4), backgroundImageBuffer.data(), &err)));
		if (!checkErr(err, "cl::Image2D(...backgroundImage...)")) return false;
	}
	return true;
}

// render function for mesh export
bool cOpenClEngineRenderFractal::Render(std::vector<double> *distances, std::vector<double> *colors,
	std::vector<int> *iterations, int sliceIndex, bool *stopRequest, sRenderData *renderData,
	size_t dataOffset)
{
	Q_UNUSED(renderData);
	Q_UNUSED(stopRequest);

	constantInMeshExportBuffer->sliceIndex = sliceIndex;
	if (constantInMeshExportBufferD) constantInMeshExportBufferD->sliceIndex = sliceIndex;

	// writing inOut to queue
	if (!WriteBuffersToQueue()) return false;

	// assign parameters to kernel
	if (!AssignParametersToKernel(0)) return false;

	optimalJob.stepSizeX = constantInMeshExportBuffer->sliceWidth;
	size_t pixelsLeftX = optimalJob.stepSizeX;

	optimalJob.stepSizeY = constantInMeshExportBuffer->sliceHeight;
	size_t pixelsLeftY = optimalJob.stepSizeY;

	// processing queue
	if (!ProcessQueue(0, 0, pixelsLeftX, pixelsLeftY)) return false;

	if (!ReadBuffersFromQueue()) return false;

	for (int y = 0; y < constantInMeshExportBuffer->sliceHeight; y++)
	{
		for (int x = 0; x < constantInMeshExportBuffer->sliceWidth; x++)
		{
			size_t address = x + y * constantInMeshExportBuffer->sliceWidth;
			double distance;
			double color = 0.0;
			if (GetDoublePrecision())
			{
				distance = (reinterpret_cast<cl_double *>(
					outputBuffers[0][outputMeshDistancesIndex].ptr.get()))[address];
				if (colors)
					color = (reinterpret_cast<cl_double *>(
						outputBuffers[0][outputMeshColorsIndex].ptr.get()))[address];
			}
			else
			{
				distance = (reinterpret_cast<cl_float *>(
					outputBuffers[0][outputMeshDistancesIndex].ptr.get()))[address];
				if (colors)
					color = (reinterpret_cast<cl_float *>(
						outputBuffers[0][outputMeshColorsIndex].ptr.get()))[address];
			}
			(*distances)[address + dataOffset] = distance;

			if (colors) (*colors)[address + dataOffset] = color;

			if (iterations)
			{
				int iters = (reinterpret_cast<cl_int *>(
					outputBuffers[0][outputMeshIterationsIndex].ptr.get()))[address];
				(*iterations)[address + dataOffset] = iters;
			}
		}
	}

	return true;
}

double cOpenClEngineRenderFractal::CalculateDistance(CVector3 point)
{
	pointToCalculateDistance = {{cl_float(point.x), cl_float(point.y), cl_float(point.z)}};
	pointToCalculateDistanceDouble = toClDouble3(point);

	// writing inOut to queue
	if (!WriteBuffersToQueue()) return false;

	// assign parameters to kernel
	if (!AssignParametersToKernel(0)) return false;

	// processing queue
	if (!ProcessQueue(0, 0, 1, 1)) return false;

	if (!ReadBuffersFromQueue()) return false;

	double distance;
	if (GetDoublePrecision())
		distance =
			(reinterpret_cast<cl_double *>(outputBuffers[0][outputMeshDistancesIndex].ptr.get()))[0];
	else
		distance =
			(reinterpret_cast<cl_float *>(outputBuffers[0][outputMeshDistancesIndex].ptr.get()))[0];

	return distance;
}

void cOpenClEngineRenderFractal::SetMeshExportParameters(const sClMeshExport *meshParams,
	const CVector3 &limitMin, const CVector3 &limitMax, double distThresh)
{
	*constantInMeshExportBuffer = *meshParams;

	if (constantInMeshExportBufferD)
	{
		constantInMeshExportBufferD->limitMin = toClDouble3(limitMin);
		constantInMeshExportBufferD->limitMax = toClDouble3(limitMax);
		constantInMeshExportBufferD->distThresh = distThresh;
		constantInMeshExportBufferD->size = toClInt3(meshParams->size.x, meshParams->size.y, meshParams->size.z);
		constantInMeshExportBufferD->maxiter = meshParams->maxiter;
		constantInMeshExportBufferD->sliceWidth = meshParams->sliceWidth;
		constantInMeshExportBufferD->sliceHeight = meshParams->sliceHeight;
		constantInMeshExportBufferD->sliceIndex = meshParams->sliceIndex;
		constantInMeshExportBufferD->coloredMesh = meshParams->coloredMesh;
	}

	if (meshParams->coloredMesh)
	{
		definesCollector += " -DMESH_EXPORT_COLOR";
	}
}

#endif
