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
 * test for the results of renders without GUI
 */

#include <memory>

#include <QDir>
#include <QFile>
#include <QtTest>

#include "animation_frames.hpp"
#include "file_image.hpp"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "global_data.hpp"
#include "headless.h"
#include "initparameters.hpp"
#include "interface.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"
#include "stereo.h"

// called by Test::testKeyframe(), the exit code of the program depends on these results
void TestHeadlessResult(const QString &testFolder)
{
	// sets the global data back at the end of the test, also when a check fails
	const auto oldPar = gPar;
	const auto oldParFractal = gParFractal;
	const auto oldFrames = gAnimFrames;
	const auto oldKeyframes = gKeyframes;
	const std::shared_ptr<void> restore(nullptr,
		[=](void *)
		{
			gPar = oldPar;
			gParFractal = oldParFractal;
			gAnimFrames = oldFrames;
			gKeyframes = oldKeyframes;
		});

	gPar.reset(new cParameterContainer(*oldPar));
	gParFractal.reset(new cFractalContainer(*oldParFractal));
	gAnimFrames.reset(new cAnimationFrames());
	gKeyframes.reset(new cKeyframes());
	gPar->Set("image_width", 8);
	gPar->Set("image_height", 8);
	gPar->Set("opencl_enabled", false);

	cHeadless headless(gMainInterface);
	const QString folder = testFolder + QDir::separator();
	const QString missingFolder = folder + "missing" + QDir::separator();

	for (const QString format : {"png", "png16", "jpg"})
	{
		headless.RenderStillImage(folder + "image", format);
		QVERIFY2(headless.IsCompleted(), qPrintable(format));
		headless.RenderStillImage(missingFolder + "image", format);
		QVERIFY2(!headless.IsCompleted(), qPrintable(format));
	}

	// the file from the first rendering can't be replaced
	QFile oldImage(folder + "image.png");
	QVERIFY(oldImage.setPermissions(QFile::ReadOwner | QFile::ReadUser));
	const bool canStillWrite = oldImage.open(QIODevice::ReadWrite); // for example as root
	oldImage.close();
	headless.RenderStillImage(folder + "image", "png");
	QVERIFY(oldImage.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser));
	QCOMPARE(headless.IsCompleted(), canStillWrite);

	// two frames of a flight animation and of a keyframe animation
	gKeyframes->AddAnimatedParameter("main_fov", gPar, gParFractal);
	for (int i = 0; i < 2; i++)
	{
		gAnimFrames->AddFrame(gPar, gParFractal, 1);
		gKeyframes->AddFrame(gPar, gParFractal, 2);
	}
	gPar->Set("flight_animation_image_type", int(ImageFileSave::IMAGE_FILE_TYPE_PNG));
	gPar->Set("keyframe_animation_image_type", int(ImageFileSave::IMAGE_FILE_TYPE_PNG));
	gPar->Set("flight_first_to_render", 0);
	gPar->Set("flight_last_to_render", 0);
	gPar->Set("keyframe_first_to_render", 0);
	gPar->Set("keyframe_last_to_render", 2);

	for (const bool isFlight : {true, false})
	{
		const QString type = isFlight ? "flight" : "keyframes";
		// renders the animation into its own folder and tells whether all frames are saved
		const auto render = [&](const QString &name)
		{
			const QString dir = folder + type + "_" + name + QDir::separator();
			QDir().mkpath(dir);
			gPar->Set("anim_flight_dir", dir);
			gPar->Set("anim_keyframe_dir", dir);
			if (isFlight)
				headless.RenderFlightAnimation();
			else
				headless.RenderKeyframeAnimation();
			return headless.IsCompleted();
		};
		const auto file = [&](const QString &name) { return folder + type + "_" + name; };

		QVERIFY2(render("plain"), qPrintable(type));
		QVERIFY2(QFile::exists(file("plain/frame_0000001.png")), qPrintable(type));
		// the first frame is there already
		QVERIFY(QFile::remove(file("plain/frame_0000001.png")));
		QVERIFY2(render("plain"), qPrintable(type));
		QVERIFY2(QFile::exists(file("plain/frame_0000001.png")), qPrintable(type));

		gPar->Set("color_postfix", QString("_color"));
		QVERIFY2(render("postfix"), qPrintable(type));
		QVERIFY2(QFile::exists(file("postfix/frame_0000001_color.png")), qPrintable(type));
		gPar->Set("color_postfix", QString());

		gPar->Set("stereo_enabled", true);
		gPar->Set("stereo_mode", int(cStereo::stereoLeftRight));
		gPar->Set("stereoscopic_in_separate_files", true);
		QVERIFY2(render("stereo"), qPrintable(type));
		QVERIFY2(QFile::exists(file("stereo/frame_0000001_right.png")), qPrintable(type));
		gPar->Set("stereo_enabled", false);

		gPar->Set("normal_enabled", true);
		gPar->Set("normal_postfix", QString("_normal"));
		gPar->Set("save_channels_in_separate_folders", true);
		QVERIFY2(render("folders"), qPrintable(type));
		QVERIFY2(QFile::exists(file("folders/_normal/frame_0000001.png")), qPrintable(type));

		// a file has the name of the folder for the normals, so these images can't be saved
		QVERIFY(QDir().mkpath(file("blocked")));
		QFile blocker(file("blocked/_normal"));
		QVERIFY(blocker.open(QIODevice::WriteOnly));
		blocker.close();
		QVERIFY2(!render("blocked"), qPrintable(type));
		QVERIFY2(QFile::exists(file("blocked/frame_0000001.png")), qPrintable(type));
		gPar->Set("normal_enabled", false);
		gPar->Set("save_channels_in_separate_folders", false);
	}
}
