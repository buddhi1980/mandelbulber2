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
 * Test which pixels are shaded by the screen space ambient occlusion
 */

#include <memory>

#include <QtTest>

#include "cimage.hpp"
#include "fractparams.hpp"
#include "initparameters.hpp"
#include "parameters.hpp"
#include "region.hpp"
#include "render_data.hpp"
#include "ssao_worker.h"

void TestSSAORegion();

void TestSSAORegion()
{
	const int width = 41;
	const int height = 30;

	std::shared_ptr<cParameterContainer> params(new cParameterContainer());
	params->SetContainerName("main");
	InitParams(params);
	params->Set("ambient_occlusion", 1.0);
	const sParamRender paramRender(params);
	const sRenderData renderData;

	// the whole image and the halves of stereoscopic images
	const cRegion<int> regions[] = {cRegion<int>(0, 0, width, height),
		cRegion<int>(0, 0, width / 2, height), cRegion<int>(width / 2, 0, width, height),
		cRegion<int>(0, 0, width, height / 2), cRegion<int>(0, height / 2, width, height)};

	for (const cRegion<int> &region : regions)
	{
		for (int progressive : {0, 4})
		{
			std::shared_ptr<cImage> image(new cImage(width, height));
			for (int y = 0; y < height; y++)
			{
				for (int x = 0; x < width; x++)
				{
					image->PutPixelZBuffer(x, y, 1.0f);
					image->PutPixelColor(x, y, sRGB8(255, 255, 255));
					image->PutPixelOpacity(x, y, 0);
					image->PutPixelPostImage(x, y, sRGBFloat(0.0f, 0.0f, 0.0f));
				}
			}

			cSSAOWorker::sThreadData threadData;
			threadData.startLine = region.y1;
			threadData.noOfThreads = 1;
			threadData.quality = 16;
			threadData.progressive = progressive;
			threadData.color = sRGBFloat(1.0f, 1.0f, 1.0f);
			threadData.done = 0;
			threadData.stopRequest = false;
			threadData.region = region;
			cSSAOWorker worker(&paramRender, &threadData, &renderData, image);
			worker.doWork();

			// every pixel of the region is shaded and no pixel outside of it
			for (int y = 0; y < height; y++)
			{
				for (int x = 0; x < width; x++)
				{
					const bool inside = x >= region.x1 && x < region.x2 && y >= region.y1 && y < region.y2;
					const bool shaded = image->GetPixelPostImage(x, y).R > 0.0f;
					const QString text = QString("pixel %1 %2 of the region %3 %4 %5 %6, step %7")
																 .arg(x)
																 .arg(y)
																 .arg(region.x1)
																 .arg(region.y1)
																 .arg(region.x2)
																 .arg(region.y2)
																 .arg(progressive);
					QVERIFY2(shaded == inside, qPrintable(text));
				}
			}
		}
	}
}
