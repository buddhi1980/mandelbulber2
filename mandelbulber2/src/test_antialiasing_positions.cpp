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
 * test of the sample positions of antialiasing with red-cyan stereo and Monte Carlo on the CPU
 */

#include "test.hpp"

#include <memory>

#include "cimage.hpp"
#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "object_node_type.h"
#include "parameters.hpp"
#include "primitives.h"
#include "render_job.hpp"
#include "rendering_configuration.hpp"
#include "stereo.h"

namespace
{
const int width = 40;
const int height = 30;

// the outline of a sphere in front of a different background color, without any light
std::shared_ptr<cImage> RenderSphere(cStereo::enumStereoMode stereoMode, bool monteCarlo)
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractal(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitMaterialParams(1, par);
	for (int i = 0; i < fractal->size(); i++)
	{
		fractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(fractal->at(i));
	}
	InitPrimitiveParams(sPrimitiveItem(fractal::objSphere, 1, "primitive_sphere_1", "sphere"), par);
	InitNodeParams(1, par);
	par->Set(
		"node_0001_definition", QString("sphere, 1, %1, 0, 1000").arg(int(enumNodeType::primitive)));
	par->Set("primitive_sphere_1_object_id", 1000);
	par->Set("primitive_sphere_1_enabled", true);
	par->Set("primitive_sphere_1_radius", 1.0);
	par->Set("objects_tree_enable", true);
	par->Set("camera", CVector3(0.0, -5.0, 0.0));
	par->Set("target", CVector3(0.0, 0.0, 0.0));
	par->Set("camera_top", CVector3(0.0, 0.0, 1.0));
	par->Set("constant_DE_threshold", true);
	par->Set("DE_thresh", 0.0001);
	par->Set("ambient_occlusion_enabled", false);
	par->Set("DOF_enabled", false);
	par->Set("DOF_monte_carlo", monteCarlo);
	par->Set("DOF_samples", 3);
	par->Set("stereo_enabled", stereoMode != cStereo::stereoDisabled);
	par->Set("stereo_mode", int(stereoMode));
	par->Set("stereo_eye_distance", 0.5);
	par->Set("image_width", width);
	par->Set("image_height", height);
	par->Set("antialiasing_enabled", true);
	par->Set("antialiasing_size", 2);
	par->Set("opencl_enabled", false);

	std::shared_ptr<cImage> image(new cImage(width, height));
	cRenderingConfiguration config;
	config.DisableRefresh();
	config.DisableProgressiveRender();
	bool stopRequest = false;
	cRenderJob job(par, fractal, image, 1, &stopRequest);
	job.Init(cRenderJob::still, config);
	return job.Execute() ? image : nullptr;
}
} // namespace

// called by an existing test in test.cpp
void TestAntialiasingPositions()
{
	auto difference = [](float a, float b) { return fabs(a - b) > 0.02f ? 1 : 0; };

	// red-cyan: every eye has to give the same image as alone
	const auto both = RenderSphere(cStereo::stereoRedCyan, false);
	const auto left = RenderSphere(cStereo::stereoLeftEyeOnly, false);
	const auto right = RenderSphere(cStereo::stereoRightEyeOnly, false);
	// Monte Carlo without depth of field: the same image as with antialiasing alone
	const auto monteCarlo = RenderSphere(cStereo::stereoDisabled, true);
	const auto normal = RenderSphere(cStereo::stereoDisabled, false);
	QVERIFY(both && left && right && monteCarlo && normal);

	int differentEyes = 0;
	int wrongRedCyan = 0;
	int wrongMonteCarlo = 0;
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			const sRGBFloat eye1 = left->GetPixelImage(x, y);
			const sRGBFloat eye2 = right->GetPixelImage(x, y);
			const sRGBFloat mixed = both->GetPixelImage(x, y);
			differentEyes += difference(eye1.R, eye2.R);
			wrongRedCyan += difference(mixed.R, eye1.R) | difference(mixed.G, eye2.G);
			wrongMonteCarlo +=
				difference(monteCarlo->GetPixelImage(x, y).R, normal->GetPixelImage(x, y).R);
		}
	}
	QVERIFY(differentEyes > 10);
	// the random steps of the rays can change a pixel at the edge
	const QString wrong =
		QString("wrong pixels: red-cyan %1, Monte Carlo %2").arg(wrongRedCyan).arg(wrongMonteCarlo);
	QVERIFY2(wrongRedCyan <= 3 && wrongMonteCarlo <= 3, qPrintable(wrong));
}
