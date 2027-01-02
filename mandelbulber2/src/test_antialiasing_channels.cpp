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
 * test of the image channels of pixels which are calculated from several samples on the CPU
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

namespace
{
// a sphere at distance 4 in front of a bigger one at distance 10
std::shared_ptr<cImage> RenderSpheres(int width, int height, bool antialiasing)
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractal(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitMaterialParams(1, par);
	InitLightParams(1, par);
	// a light with shadows, it needs an own node
	InitNodeParams(3, par);
	par->Set("node_0003_definition", QString("light, 3, %1, 0, 1").arg(int(enumNodeType::light)));
	par->Set("light1_is_defined", true);
	for (int i = 0; i < fractal->size(); i++)
	{
		fractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(fractal->at(i));
	}
	const CVector3 positions[] = {CVector3(-0.5, 0.0, 0.0), CVector3(1.0, 6.0, 0.0)};
	const double radii[] = {1.0, 2.5};
	for (int i = 1; i <= 2; i++)
	{
		const QString name = QString("primitive_sphere_%1").arg(i);
		const QString node = QString("node_000%1").arg(i);
		InitPrimitiveParams(sPrimitiveItem(fractal::objSphere, i, name, "sphere"), par);
		InitNodeParams(i, par);
		par->Set(node + "_definition",
			QString("sphere, %1, %2, 0, %3").arg(i).arg(int(enumNodeType::primitive)).arg(999 + i));
		par->Set(node + "_position", positions[i - 1]);
		par->Set(name + "_object_id", 999 + i);
		par->Set(name + "_enabled", true);
		par->Set(name + "_radius", radii[i - 1]);
	}
	par->Set("objects_tree_enable", true);
	par->Set("camera", CVector3(0.0, -5.0, 0.0));
	par->Set("target", CVector3(0.0, 0.0, 0.0));
	par->Set("camera_top", CVector3(0.0, 0.0, 1.0));
	// the size of the image must not change the surface, and the random steps of the rays only a
	// little
	par->Set("constant_DE_threshold", true);
	par->Set("DE_thresh", 0.00001);
	par->Set("image_width", width);
	par->Set("image_height", height);
	par->Set("antialiasing_enabled", antialiasing);
	par->Set("antialiasing_size", 2);
	par->Set("opencl_enabled", false);
	for (const QString channel : {"normal", "normalWorld", "specular", "world", "shadow_channel"})
		par->Set(channel + "_enabled", true);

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
void TestAntialiasingChannels()
{
	const int width = 40;
	const int height = 30;
	const std::shared_ptr<cImage> pixels = RenderSpheres(width, height, true);
	// the samples of a pixel are 2 x 2 pixels of an image which is twice as large
	const std::shared_ptr<cImage> samples = RenderSpheres(2 * width, 2 * height, false);
	QVERIFY(pixels && samples);

	auto toVector = [](const sRGBFloat &value) { return CVector3(value.R, value.G, value.B); };
	int edges = 0;
	int wrongNormals = 0;
	int wrongWorldNormals = 0;
	int wrongPositions = 0;
	int wrongSpecular = 0;
	int wrongShadows = 0;
	int shadowEdges = 0;
	double maxSpecular = 0.0;
	for (int y = 1; y < height - 1; y++)
	{
		for (int x = 1; x < width - 1; x++)
		{
			CVector3 normal, position, specular, shadows;
			int hits = 0;
			for (int i = 0; i < 4; i++)
			{
				// the first line of the image is the highest one, and the samples go upwards
				const int x2 = 2 * x + i / 2;
				const int y2 = 2 * y - i % 2;
				specular += toVector(samples->GetPixelSpecular(x2, y2)) * 0.25;
				shadows += toVector(samples->GetPixelShadows(x2, y2)) * 0.25;
				if (samples->GetPixelZBuffer(x2, y2) > 1e19) continue;
				normal += toVector(samples->GetPixelNormalWorld(x2, y2));
				position += toVector(samples->GetPixelWorld(x2, y2));
				hits++;
			}
			// the random steps of the rays change the light a little, mostly in the highlight
			if ((toVector(pixels->GetPixelSpecular(x, y)) - specular).Length()
					> 0.05 + 0.1 * specular.Length())
				wrongSpecular++;
			if ((toVector(pixels->GetPixelShadows(x, y)) - shadows).Length() > 0.1) wrongShadows++;
			if (shadows.x > 0.1 && shadows.x < 0.9) shadowEdges++;
			maxSpecular = qMax(maxSpecular, specular.x);
			if (hits == 0) continue;

			if (hits < 4) edges++;
			normal.Normalize();
			// the camera looks in the direction of the y axis
			const CVector3 screenNormal(
				(1.0 + normal.x) / 2.0, (1.0 + normal.z) / 2.0, (1.0 - normal.y) / 2.0);
			position = position / hits;
			if ((toVector(pixels->GetPixelNormal(x, y)) - screenNormal).Length() > 0.01) wrongNormals++;
			if ((toVector(pixels->GetPixelNormalWorld(x, y)) - normal).Length() > 0.01)
				wrongWorldNormals++;
			if ((toVector(pixels->GetPixelWorld(x, y)) - position).Length() > 0.01) wrongPositions++;
		}
	}
	QVERIFY(edges > 5);
	QVERIFY(shadowEdges > 5);
	QVERIFY(maxSpecular > 0.5);
	const QString wrong = QString(
		"wrong pixels: normal %1, world normal %2, position %3, "
		"specular %4, shadows %5")
													.arg(wrongNormals)
													.arg(wrongWorldNormals)
													.arg(wrongPositions)
													.arg(wrongSpecular)
													.arg(wrongShadows);
	QVERIFY2(wrongNormals + wrongWorldNormals + wrongPositions + wrongSpecular + wrongShadows == 0,
		qPrintable(wrong));
}
