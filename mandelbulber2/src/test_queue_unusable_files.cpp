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
 * test of a render queue with missing and broken settings files
 */

#include <atomic>
#include <memory>
#include <thread>

#include <QtTest/QtTest>

#include "cimage.hpp"
#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "interface.hpp"
#include "parameters.hpp"
#include "queue.hpp"
#include "render_queue.hpp"
#include "settings.hpp"

// called by Test::renderSceneWithoutObjects()
void TestQueueUnusableFiles(const QString &folder)
{
	const QString path = folder + QDir::separator();
	const QString imageFolder = path + "queueImages";
	QVERIFY(QDir().mkpath(imageFolder));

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
	QVERIFY(settings.SaveToFile(path + "good.fract"));

	const auto writeFile = [](const QString &fileName, const QByteArray &content)
	{
		QFile file(fileName);
		return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
	};
	const QString brokenFile = path + "unusableQueue" + QDir::separator() + "broken.fract";
	QVERIFY(QDir().mkpath(path + "unusableQueue"));
	QVERIFY(writeFile(brokenFile, "this is no settings file\n\n\n\n"));
	const QString list =
		path + "missing.fract STILL\n" + brokenFile + " STILL\n" + path + "good.fract STILL\n";
	QVERIFY(writeFile(path + "otherUnusable.fractlist", list.toUtf8()));

	const QString oldImageFolder = gPar->Get<QString>("default_image_path");
	gPar->Set("default_image_path", imageFolder);
	cQueue *oldQueue = gQueue;
	std::unique_ptr<cQueue> queue(
		new cQueue(gMainInterface, path + "unusable.fractlist", path + "unusableQueue", nullptr));
	gQueue = queue.get();
	queue->AppendList(path + "otherUnusable.fractlist");
	const int entriesBefore = queue->GetQueueSize();

	// stops the queue when it doesn't come to an end
	std::atomic<bool> finished(false);
	std::atomic<bool> stopped(false);
	std::thread watchdog(
		[&finished, &stopped, &queue]()
		{
			for (int i = 0; i < 200 && !finished; i++)
				QThread::msleep(100);
			stopped = !finished;
			while (!finished)
			{
				queue->stopRequest = true;
				QThread::msleep(10);
			}
		});
	cRenderQueue renderQueue(std::shared_ptr<cImage>(new cImage(5, 5)));
	renderQueue.slotRenderQueue();
	finished = true;
	watchdog.join();
	const int entriesAfter = queue->GetQueueSize();

	gQueue = oldQueue;
	gPar->Set("default_image_path", oldImageFolder);

	QCOMPARE(entriesBefore, 3);
	QVERIFY2(!stopped, "the queue doesn't end");
	QCOMPARE(entriesAfter, 0);
	// only the good scene is rendered, and the broken file isn't deleted
	QCOMPARE(QDir(imageFolder).entryList({"*.fract"}, QDir::Files), QStringList("good.fract"));
	QVERIFY(QFile::exists(brokenFile));
}
