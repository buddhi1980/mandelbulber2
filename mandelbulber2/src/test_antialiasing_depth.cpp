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
 * test of the depth of pixels which are calculated from several samples on the CPU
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
	// the size of the image must not change the surface
	par->Set("constant_DE_threshold", true);
	par->Set("DE_thresh", 0.0001);
	par->Set("image_width", width);
	par->Set("image_height", height);
	par->Set("antialiasing_enabled", antialiasing);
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
void TestAntialiasingDepth()
{
	const int width = 40;
	const int height = 30;
	const std::shared_ptr<cImage> pixels = RenderSpheres(width, height, true);
	// the samples of a pixel are 2 x 2 pixels of an image which is twice as large
	const std::shared_ptr<cImage> samples = RenderSpheres(2 * width, 2 * height, false);
	QVERIFY(pixels && samples);

	int edges = 0;
	int edgesToBackground = 0;
	int wrong = 0;
	for (int y = 1; y < height - 1; y++)
	{
		for (int x = 1; x < width - 1; x++)
		{
			double inverseSum = 0.0;
			int hits = 0;
			double nearest = 1e20;
			double farthest = 0.0;
			for (int i = 0; i < 4; i++)
			{
				// the first line of the image is the highest one, and the samples go upwards
				const double depth = samples->GetPixelZBuffer(2 * x + i / 2, 2 * y - i % 2);
				if (depth > 1e19) continue;
				hits++;
				inverseSum += 1.0 / depth;
				nearest = qMin(nearest, depth);
				farthest = qMax(farthest, depth);
			}
			const double expected = hits > 0 ? hits / inverseSum : 1e20;
			if (fabs(pixels->GetPixelZBuffer(x, y) / expected - 1.0) > 0.001) wrong++;
			if (hits > 0 && hits < 4) edgesToBackground++;
			if (farthest > nearest + 2.0) edges++;
		}
	}
	QVERIFY(edges > 5);
	QVERIFY(edgesToBackground > 5);
	QCOMPARE(wrong, 0);
}
