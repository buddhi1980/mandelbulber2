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
 * test of the world position channel of OpenCL pixels with several samples
 */

#include "test.hpp"

#include "cimage.hpp"
#include "opencl_engine_render_fractal.h"

// called by an existing test in test.cpp
void TestOpenClWorldPosition()
{
#ifdef USE_OPENCL
	const float background = 1e20f;
	auto image = std::make_shared<cImage>(1, 1);
	sImageOptional channels;
	channels.optionalWorld = true;
	channels.optionalNormalWorld = true;
	QVERIFY(image->ChangeSize(1, 1, channels));

	// the position on the x axis is the depth, and the normal is always (0, -1, 0)
	auto renderSamples = [&](const QList<float> &depths)
	{
		for (int i = 0; i < depths.size(); i++)
		{
			cOpenCLWorkerOutputQueue::sClSingleOutput output;
			output.monteCarloLoop = i + 1;
			sClPixel pixel = {};
			pixel.zBuffer = depths[i];
			pixel.world.s0 = depths[i];
			pixel.world.s1 = 5.0f;
			pixel.normalWorld.s1 = -1.0f;
			cOpenClEngineRenderFractal::MixChannels(output, pixel, image, 0, 0, sRGBFloat(), true);
			// any depth of an object is right here
			const bool wasHit = i > 0 && image->GetPixelZBuffer(0, 0) < 1e19f;
			if (depths[i] < 1e19f || !wasHit) image->PutPixelZBuffer(0, 0, depths[i]);
		}
		return image->GetPixelWorld(0, 0);
	};

	// one sample, and the average of several samples
	sRGBFloat position = renderSamples({2.0f});
	QCOMPARE(position.R, 2.0f);
	QCOMPARE(position.G, 5.0f);
	position = renderSamples({2.0f, 4.0f, 6.0f});
	QVERIFY2(fabs(position.R - 4.0f) < 1e-5f, qPrintable(QString::number(position.R)));
	QVERIFY2(fabs(position.G - 5.0f) < 1e-5f, qPrintable(QString::number(position.G)));

	// samples of the background are left out in any order
	const QList<QList<float>> pixels({{2.0f, background, background}, {background, 2.0f, background},
		{background, background, 2.0f}});
	for (const QList<float> &samples : pixels)
	{
		position = renderSamples(samples);
		QVERIFY2(fabs(position.R - 2.0f) < 1e-5f, qPrintable(QString::number(position.R)));
	}

	// the channel of the normals stays as it is
	QCOMPARE(image->GetPixelNormalWorld(0, 0).G, -1.0f);
#endif // USE_OPENCL
}
