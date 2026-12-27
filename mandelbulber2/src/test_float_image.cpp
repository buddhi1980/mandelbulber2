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
 * Test of colour values above white in float image files
 */

#include "test.hpp"

#include <vector>

#include <QDir>

#include "cimage.hpp"
#include "file_image.hpp"

#ifdef USE_TIFF
#include "tiffio.h"
#endif // USE_TIFF

// called by Test::testImageSaveWrapper()
void TestFloatImageValues(const QString &folder)
{
	// 32 bit TIFF files keep values above the white of the screen, and the two halves of a stereo
	// image have the image adjustments, also when they are saved in a float format
	std::shared_ptr<cImage> image(new cImage(4, 2));
	sImageAdjustments adjustments;
	adjustments.brightness = 2.0f;
	image->SetImageParameters(adjustments);
	for (int y = 0; y < 2; y++)
		for (int x = 0; x < 4; x++)
			image->PutPixelPostImage(x, y, sRGBFloat(0.25f, 0.5f * x, 3.0f));
	image->CompileImage();
	const QList<float> expected({0.5f, 3.0f, 6.0f}); // pixel 3

	image->SetStereoLeftRight(true);
	std::shared_ptr<cImage> left(new cImage(1, 1));
	std::shared_ptr<cImage> right(new cImage(1, 1));
	image->GetStereoLeftRightImages(left, right);
	QCOMPARE(int(right->GetWidth()), 2);
	QCOMPARE(right->GetPixelImageAdjusted(1, 1).R, expected[0]);
	QCOMPARE(right->GetPixelImageAdjusted(1, 1).G, expected[1]);
	QCOMPARE(left->GetPixelImageAdjusted(1, 1).B, expected[2]);

#ifdef USE_TIFF
	for (bool alpha : {false, true})
	{
		const QString name = folder + QDir::separator() + "float.tiff";
		const ImageFileSave::structSaveImageChannel channel(
			ImageFileSave::IMAGE_CONTENT_COLOR, ImageFileSave::IMAGE_CHANNEL_QUALITY_32, "");
		ImageFileSaveTIFF saver(name, image, ImageFileSave::ImageConfig());
		QVERIFY(saver.SaveTIFF(name, image, channel, alpha));
		TIFF *tiff = TIFFOpen(name.toLocal8Bit().constData(), "r");
		QVERIFY(tiff);
		std::vector<float> line(16);
		const int bytes = int(TIFFScanlineSize(tiff));
		const int result = TIFFReadScanline(tiff, line.data(), 0);
		TIFFClose(tiff);
		const int channels = alpha ? 4 : 3;
		QCOMPARE(bytes, int(4 * channels * sizeof(float)));
		QCOMPARE(result, 1);
		for (int i = 0; i < 3; i++)
			QCOMPARE(line[3 * channels + i], expected[i]);
	}
#endif // USE_TIFF
}
