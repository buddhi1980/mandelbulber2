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
 * test of the render queue when an image or its settings can not be saved
 */

#include <memory>

#include <QtTest/QtTest>

#include "cimage.hpp"
#include "file_image.hpp"
#include "files.h"
#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "interface.hpp"
#include "parameters.hpp"
#include "queue.hpp"
#include "render_queue.hpp"
#include "settings.hpp"

// called by Test::netRenderFileNotSaved()
void TestQueueImageNotSaved(const QString &folder)
{
	const QString path = folder + QDir::separator();
	const QString imageFolder = path + "queueImageNotSaved";
	const QString queueFolder = path + "imageNotSavedQueue";

	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	InitNodeParams(1, par);
	InitMaterialParams(1, par);
	for (int i = 0; i < fractPar->size(); i++)
	{
		fractPar->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(fractPar->at(i));
	}
	par->Set("image_width", 5);
	par->Set("image_height", 5);
	cSettings settings(cSettings::formatCondensedText);
	settings.CreateText(par, fractPar);
	QVERIFY(settings.SaveToFile(path + "first.fract"));
	QVERIFY(settings.SaveToFile(path + "second.fract"));

	// sets the global data back at the end of the test, also when a check fails
	const auto oldPar = gPar;
	cQueue *oldQueue = gQueue;
	std::unique_ptr<cQueue> queue(
		new cQueue(gMainInterface, path + "imageNotSaved.fractlist", queueFolder, nullptr));
	const std::shared_ptr<void> restore(nullptr,
		[=](void *)
		{
			gPar = oldPar;
			gQueue = oldQueue;
		});
	gQueue = queue.get();
	gPar.reset(new cParameterContainer(*oldPar));
	gPar->Set("opencl_enabled", false);
	gPar->Set("default_image_path", imageFolder);
	gPar->Set("queue_image_format", int(ImageFileSave::IMAGE_FILE_TYPE_PNG));

	const std::shared_ptr<cImage> image(new cImage(5, 5));
	cRenderQueue renderQueue(image);
	const auto files = [](const QString &dir, const QString &filter)
	{ return QDir(dir).entryList({filter}, QDir::Files, QDir::Name); };
	const auto addEntries = [&]()
	{
		queue->Append(path + "first.fract", cQueue::queue_STILL);
		queue->Append(path + "second.fract", cQueue::queue_STILL);
	};
	const auto entriesLeft = [&]()
	{
		// every entry has its settings file
		const int entries = queue->GetQueueSize();
		return int(files(queueFolder, "*.fract").size()) == entries ? entries : -1;
	};

	addEntries();
	QCOMPARE(entriesLeft(), 2);

	// the image folder doesn't exist
	renderQueue.slotRenderQueue();
	QCOMPARE(entriesLeft(), 2);

	QVERIFY(QDir().mkpath(imageFolder));
	renderQueue.slotRenderQueue();
	QCOMPARE(entriesLeft(), 0);
	QCOMPARE(int(files(imageFolder, "*.png").size()), 2);
	QCOMPARE(int(files(imageFolder, "*.fract").size()), 2);

	// the image or the copy of the settings from an earlier render can't be replaced
	for (const QString filter : {"queue_first*.png", "queue_first*.fract"})
	{
		addEntries();
		QCOMPARE(int(files(imageFolder, filter).size()), 1);
		QFile oldFile(imageFolder + QDir::separator() + files(imageFolder, filter).first());
		QVERIFY(oldFile.setPermissions(QFile::ReadOwner | QFile::ReadUser));
		const bool canStillWrite = oldFile.open(QIODevice::ReadWrite); // for example as root
		oldFile.close();
		renderQueue.slotRenderQueue();
		QVERIFY(oldFile.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser));
		QCOMPARE(entriesLeft(), canStillWrite ? 0 : 2);
		renderQueue.slotRenderQueue();
		QCOMPARE(entriesLeft(), 0);
	}

	// the second of the files of an image can't be saved: a file has the name of its folder
	gPar->Set("normal_enabled", true);
	gPar->Set("normal_postfix", QString("_normal"));
	gPar->Set("save_channels_in_separate_folders", true);
	QFile blocker(imageFolder + QDir::separator() + "_normal");
	QVERIFY(blocker.open(QIODevice::WriteOnly));
	blocker.close();
	addEntries();
	renderQueue.slotRenderQueue();
	QCOMPARE(entriesLeft(), 2);
	QVERIFY(blocker.remove());
	renderQueue.slotRenderQueue();
	QCOMPARE(entriesLeft(), 0);
	QCOMPARE(int(files(imageFolder + QDir::separator() + "_normal", "*.png").size()), 2);
	gPar->Set("normal_enabled", false);
	gPar->Set("save_channels_in_separate_folders", false);

	// SaveImage() names all files which it writes and no others, also when the alpha channel is
	// inside of the colour image
	QList<ImageFileSave::enumImageFileType> fileTypes = {ImageFileSave::IMAGE_FILE_TYPE_PNG};
#ifdef USE_TIFF
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_TIFF);
#endif
#ifdef USE_JXL
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_JXL);
#endif
#ifdef USE_EXR
	fileTypes.append(ImageFileSave::IMAGE_FILE_TYPE_EXR);
#endif
	gPar->Set("alpha_enabled", true);
	gPar->Set("alpha_postfix", QString("_alpha"));
	for (const QString channel : {"color", "alpha"})
		gPar->Set(channel + "_quality", int(ImageFileSave::IMAGE_CHANNEL_QUALITY_16));
	for (const bool appendAlpha : {false, true})
	{
		gPar->Set("append_alpha_png", appendAlpha);
		gPar->Set("append_alpha_jxl", appendAlpha);
		for (const auto fileType : fileTypes)
		{
			const QString extension = ImageFileSave::ImageFileExtension(fileType);
			const QString dir = path + "savedFiles_" + extension + (appendAlpha ? "_append" : "");
			QVERIFY(QDir().mkpath(dir));
			QStringList names;
			for (const QString &file :
				SaveImage(dir + QDir::separator() + "image." + extension, fileType, image))
				names.append(QFileInfo(file).fileName());
			names.sort();
			QVERIFY(!names.isEmpty());
			QCOMPARE(names, files(dir, "*"));
		}
	}

	// so the queue also takes these images as saved
	for (const auto fileType : fileTypes)
	{
		gPar->Set("queue_image_format", int(fileType));
		addEntries();
		renderQueue.slotRenderQueue();
		QVERIFY2(entriesLeft() == 0, qPrintable(ImageFileSave::ImageFileExtension(fileType)));
	}
}
