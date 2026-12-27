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
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "global_data.hpp"
#include "headless.h"
#include "initparameters.hpp"
#include "interface.hpp"
#include "parameters.hpp"

// called by Test::testKeyframe(), the exit code of the program depends on these results
void TestHeadlessResult(const QString &testFolder)
{
	// sets the global data back at the end of the test, also when a check fails
	const auto oldPar = gPar;
	const auto oldParFractal = gParFractal;
	const auto oldFrames = gAnimFrames;
	const std::shared_ptr<void> restore(nullptr,
		[=](void *)
		{
			gPar = oldPar;
			gParFractal = oldParFractal;
			gAnimFrames = oldFrames;
		});

	gPar.reset(new cParameterContainer(*oldPar));
	gParFractal.reset(new cFractalContainer(*oldParFractal));
	gAnimFrames.reset(new cAnimationFrames());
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

	gAnimFrames->AddFrame(gPar, gParFractal, 1);
	gAnimFrames->AddFrame(gPar, gParFractal, 1);
	gPar->Set("flight_first_to_render", 0);
	gPar->Set("flight_last_to_render", 0);
	gPar->Set("anim_flight_dir", folder);
	headless.RenderFlightAnimation();
	QVERIFY(headless.IsCompleted());
	QVERIFY(
		QFile::exists(folder + "frame_0000001.png") || QFile::exists(folder + "frame_0000001.jpg"));
}
