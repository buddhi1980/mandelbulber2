/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * test of files with names outside of the local code page
 */

#include <memory>

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QtTest/QtTest>

#include "audio_track.h"
#include "cimage.hpp"
#include "file_image.hpp"
#include "files.h"
#include "radiance_hdr.h"

// Called by Test::ensureFileExtension()
// Images, textures and sounds are saved and loaded in a folder with a Japanese, a Polish and a
// Russian name. No code page of Windows has all these characters.
void TestUnicodeFileNames(const QString &parentFolder)
{
	const QString folder = parentFolder + QDir::separator()
												 + QString::fromUtf8("\xE6\x97\xA5\xE6\x9C\xAC \xC5\x82 \xD0\x96");
	QVERIFY(QDir().mkpath(folder));
	const QString name = folder + QDir::separator();
	std::shared_ptr<cImage> image(new cImage(16, 8));

	// images, a missing file is not an error for all formats
	const QList<ImageFileSave::enumImageFileType> types = {ImageFileSave::IMAGE_FILE_TYPE_PNG,
		ImageFileSave::IMAGE_FILE_TYPE_JPG,
#ifdef USE_TIFF
		ImageFileSave::IMAGE_FILE_TYPE_TIFF,
#endif
#ifdef USE_EXR
		ImageFileSave::IMAGE_FILE_TYPE_EXR,
#endif
		ImageFileSave::IMAGE_FILE_TYPE_HDR};
	QStringList missing;
	for (const auto type : types)
	{
		const QString extension = ImageFileSave::ImageFileExtension(type);
		SaveImage(name + "image." + extension, type, image, nullptr);
		if (!QFile::exists(name + "image." + extension)) missing << extension;
	}

	std::vector<sRGB16> image16(16 * 8);
	ImageFileSavePNG::SavePNG16(name + "image16.png", 16, 8, image16.data());
	if (!QFile::exists(name + "image16.png")) missing << "16 bit png";
	QVERIFY2(missing.isEmpty(), qPrintable("not saved: " + missing.join(", ")));

	// textures
	int width = 0;
	int height = 0;
	QCOMPARE(int(LoadPNG(name + "image16.png", width, height).size()), 16 * 8);
	QCOMPARE(width, 16);
	cRadianceHDR radiance;
	QVERIFY(radiance.Init(name + "image.hdr", &width, &height));
	std::vector<sRGBFloat> pixels;
	radiance.Load(&pixels);
	QCOMPARE(int(pixels.size()), 16 * 8);

	// copy of a file
	QCOMPARE(fcopy(name + "image.png", name + "copy.png"), 0);
	QVERIFY(QFile::exists(name + "copy.png"));

#ifdef USE_SNDFILE
	const int samples = 44100;
	QFile file(name + "sound.wav");
	QVERIFY(file.open(QIODevice::WriteOnly));
	QDataStream stream(&file);
	stream.setByteOrder(QDataStream::LittleEndian);
	stream.writeRawData("RIFF", 4);
	stream << quint32(36 + samples * 2);
	stream.writeRawData("WAVEfmt ", 8);
	stream << quint32(16) << quint16(1) << quint16(1) << quint32(44100) << quint32(88200)
				 << quint16(2) << quint16(16);
	stream.writeRawData("data", 4);
	stream << quint32(samples * 2);
	for (int i = 0; i < samples; i++)
		stream << qint16(i % 100 * 100);
	file.close();
	cAudioTrack track;
	track.LoadAudio(name + "sound.wav");
	QVERIFY(track.isLoaded());
#endif
}
