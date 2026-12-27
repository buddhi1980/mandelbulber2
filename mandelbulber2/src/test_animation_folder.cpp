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
 * Test of the output folder of animations
 */

#include "test.hpp"

#include "animation_flight.hpp"
#include "animation_frames.hpp"
#include "animation_keyframes.hpp"
#include "cimage.hpp"
#include "files.h"
#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "interface.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"
#include "settings.hpp"
#include "system.hpp"
#include "system_directories.hpp"

void Test::animationFolderSeparator() const
{
	if (IsBenchmarking()) return;
	QCOMPARE(FolderWithSeparator("frames"), QString("frames") + QDir::separator());
	QCOMPARE(FolderWithSeparator("a/frames/"), QString("a/frames/"));
	QCOMPARE(FolderWithSeparator(QString("frames") + QDir::separator()),
		QString("frames") + QDir::separator());
	QCOMPARE(FolderWithSeparator(""), QString(""));

	// the frames are saved in the folder, also when its name has no separator at the end
	const QString examples =
		systemDirectories.sharedDir + QDir::separator() + "examples" + QDir::separator();
	const QStringList files({"flight_anim_menger sponge_3.fract", "keyframe_anim_mandelbulb.fract"});
	for (const QString &file : files)
	{
		const bool isFlight = file.startsWith("flight");
		const QString type = isFlight ? "flight" : "keyframe";
		const QString folder = testFolder() + QDir::separator() + type;
		CreateFolder(folder);
		std::shared_ptr<cParameterContainer> testPar(new cParameterContainer());
		std::shared_ptr<cFractalContainer> testParFractal(new cFractalContainer());
		std::shared_ptr<cAnimationFrames> testAnimFrames(new cAnimationFrames());
		std::shared_ptr<cKeyframes> testKeyframes(new cKeyframes());
		testPar->SetContainerName("main");
		InitParams(testPar);
		InitNodeParams(1, testPar);
		InitMaterialParams(1, testPar);
		for (int i = 0; i < testParFractal->size(); i++)
		{
			testParFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
			InitFractalParams(testParFractal->at(i));
		}
		cSettings parSettings(cSettings::formatFullText);
		parSettings.BeQuiet(true);
		parSettings.LoadFromFile(examples + file);
		parSettings.Decode(testPar, testParFractal, testAnimFrames, testKeyframes);
		testPar->Set("image_width", 5);
		testPar->Set("image_height", 5);
		testPar->Set(type + "_first_to_render", 50);
		testPar->Set(type + "_last_to_render", 50);
		testPar->Set("anim_" + type + "_dir", folder);

		std::shared_ptr<cImage> image(new cImage(5, 5));
		if (isFlight)
		{
			cFlightAnimation animation(
				gMainInterface, testAnimFrames, image, nullptr, testPar, testParFractal, nullptr);
			QVERIFY(animation.slotRenderFlight());
		}
		else
		{
			cKeyframeAnimation animation(
				gMainInterface, testKeyframes, image, nullptr, testPar, testParFractal, nullptr);
			QVERIFY(animation.slotRenderKeyframes());
		}
		QCOMPARE(QDir(testFolder()).entryList({type + "*"}, QDir::Files), QStringList());
		QCOMPARE(QDir(folder).entryList(QDir::Files).size(), 1);
	}
}
