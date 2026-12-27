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
 * Test of the depth of pixels which are calculated from many samples with OpenCL
 */

#include "test.hpp"

#include "cimage.hpp"
#include "denoiser.h"
#include "opencl_engine_render_fractal.h"

// called by Test::textureBlend()
void TestDepthOfSamples()
{
#ifdef USE_OPENCL
	// samples of the background are left out in any order, so that the edge of an object
	// has the depth of the object
	const float background = 1e20f;
	const QList<QList<float>> pixels({{2.0f, background, background, background, background},
		{background, background, 2.0f, background, background},
		{background, background, background, background, 2.0f}, {2.0f, 2.0f, 2.0f, 2.0f, 2.0f}});
	for (const QList<float> &samples : pixels)
	{
		float depth = 0.0f;
		for (int i = 0; i < samples.size(); i++)
			depth = cOpenClEngineRenderFractal::MixDepth(depth, samples[i], i + 1);
		QVERIFY2(fabs(depth - 2.0f) < 1e-5f, qPrintable(QString::number(depth)));
	}

	// a pixel without an object stays background, two objects are averaged
	QCOMPARE(cOpenClEngineRenderFractal::MixDepth(background, background, 2), background);
	QCOMPARE(cOpenClEngineRenderFractal::MixDepth(1.0f, 3.0f, 2), 1.5f);

	// the denoiser averages the depth of neighboring pixels: a column of an object at distance 2
	// in front of the background
	const int size = 9;
	auto image = std::make_shared<cImage>(size, size);
	cDenoiser denoiser(size, size, cDenoiser::medium);
	denoiser.AllocMem();
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			const float depth = (x == 4) ? 2.0f : background;
			image->PutPixelZBuffer(x, y, depth);
			denoiser.UpdatePixel(x, y, sRGBFloat(0.5f, 0.5f, 0.5f), depth, 1.0f);
		}
	}
	denoiser.Denoise(0, 0, size, size, false, image, 4);
	const float edge = image->GetPixelZBuffer(4, 4);
	QVERIFY2(fabs(edge - 2.0f) < 1e-5f, qPrintable(QString::number(edge)));
	QCOMPARE(image->GetPixelZBuffer(3, 4), background);
#endif // USE_OPENCL
}
