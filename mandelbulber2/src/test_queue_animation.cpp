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
 * test of rendering of animations by the render queue
 */

#include <memory>

#include <QtTest/QtTest>

#include "animation_frames.hpp"
#include "cimage.hpp"
#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "interface.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"
#include "queue.hpp"
#include "render_queue.hpp"
#include "settings.hpp"

// called by Test::testFlight()
void TestQueueAnimation(const QString &folder)
{
	const QString path = folder + QDir::separator();
	// the frames are saved in the folders of each scene, the copies of the settings in the folders
	// which are set in the program
	const QString flightFolder = path + "queueFlight";
	const QString keyframeFolder = path + "queueKeyframe";
	const QStringList names = {"scene v1.1", "scene v1.2"};
	QVERIFY(QDir().mkpath(flightFolder));
	QVERIFY(QDir().mkpath(keyframeFolder));
	for (const QString &name : names)
	{
		QVERIFY(QDir().mkpath(flightFolder + QDir::separator() + name));
		QVERIFY(QDir().mkpath(keyframeFolder + QDir::separator() + name));
	}

	// scenes with two frames of a flight and two keyframes
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
	std::shared_ptr<cAnimationFrames> frames(new cAnimationFrames());
	std::shared_ptr<cKeyframes> keyframes(new cKeyframes());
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
	frames->AddAnimatedParameter("camera", par->GetAsOneParameter("camera"), par);
	keyframes->AddAnimatedParameter("camera", par->GetAsOneParameter("camera"), par);
	for (int i = 0; i < 2; i++)
	{
		frames->AddFrame(par, fractPar, 1);
		keyframes->AddFrame(par, fractPar, 1);
	}
	for (const QString &name : names)
	{
		par->Set("anim_flight_dir", flightFolder + QDir::separator() + name + QDir::separator());
		par->Set("anim_keyframe_dir", keyframeFolder + QDir::separator() + name + QDir::separator());
		cSettings settings(cSettings::formatCondensedText);
		settings.CreateText(par, fractPar, frames, keyframes);
		QVERIFY(settings.SaveToFile(path + name + ".fract"));
	}

	// the same without frames
	cSettings settingsWithoutFrames(cSettings::formatCondensedText);
	settingsWithoutFrames.CreateText(par, fractPar);
	QVERIFY(settingsWithoutFrames.SaveToFile(path + "noFrames.fract"));

	const QString oldFlightFolder = gPar->Get<QString>("anim_flight_dir");
	const QString oldKeyframeFolder = gPar->Get<QString>("anim_keyframe_dir");
	gPar->Set("anim_flight_dir", flightFolder + QDir::separator());
	gPar->Set("anim_keyframe_dir", keyframeFolder + QDir::separator());

	cQueue *oldQueue = gQueue;
	std::unique_ptr<cQueue> queue(
		new cQueue(gMainInterface, path + "animation.fractlist", path + "animationQueue", nullptr));
	gQueue = queue.get();
	// an entry without frames doesn't keep the queue from rendering the next ones
	queue->Append(path + "noFrames.fract", cQueue::queue_FLIGHT);
	for (const QString &name : names)
	{
		queue->Append(path + name + ".fract", cQueue::queue_FLIGHT);
		queue->Append(path + name + ".fract", cQueue::queue_KEYFRAME);
	}
	const int entriesBefore = queue->GetQueueSize();

	// without GUI the queue gets no image and makes its own one
	cRenderQueue renderQueue(nullptr);
	renderQueue.slotRenderQueue();
	const int entriesAfter = queue->GetQueueSize();

	gQueue = oldQueue;
	gPar->Set("anim_flight_dir", oldFlightFolder);
	gPar->Set("anim_keyframe_dir", oldKeyframeFolder);

	QCOMPARE(entriesBefore, 5);
	QCOMPARE(entriesAfter, 0);
	const QStringList images = {"*.png", "*.jpg"};
	for (const QString &animationFolder : {flightFolder, keyframeFolder})
	{
		const QDir dir(animationFolder);
		for (const QString &name : names)
		{
			QCOMPARE(int(QDir(dir.filePath(name)).entryList(images, QDir::Files).size()), 2);
			// each scene has its own copy of the settings, also when only the part after a dot differs
			const QStringList copies = dir.entryList({"queue_" + name + "_*.fract"}, QDir::Files);
			QCOMPARE(int(copies.size()), 1);
		}
	}
	// the file of the entry without frames is not deleted
	QCOMPARE(
		int(QDir(path + "animationQueue").entryList({"queue_noFrames*"}, QDir::Files).size()), 1);
}
