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
 * test of the number of running render jobs, which quitting of the application waits for
 */

#include <memory>
#include <thread>
#include <vector>

#include <QDir>
#include <QThread>
#include <QtTest/QtTest>

#include "animation_frames.hpp"
#include "cimage.hpp"
#include "fractal_container.hpp"
#include "global_data.hpp"
#include "initparameters.hpp"
#include "interface.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"
#include "queue.hpp"
#include "render_job.hpp"
#include "render_queue.hpp"
#include "rendering_configuration.hpp"

// called by Test::renderImageSave()
void TestRunningJobs(const QString &folder)
{
	// the application waits for the queue until the image of its last item is saved
	std::shared_ptr<cParameterContainer> par(new cParameterContainer);
	std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer);
	par->SetContainerName("main");
	InitParams(par);
	for (int i = 0; i < parFractal->size(); i++)
	{
		parFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(parFractal->at(i));
	}
	par->Set("image_width", 16);
	par->Set("image_height", 16);

	const QString queueFolder = folder + QDir::separator() + "queue";
	const QString imageFolder = folder + QDir::separator() + "queue_images";
	QVERIFY(QDir().mkpath(imageFolder));
	const QString oldImageFolder = gPar->Get<QString>("default_image_path");
	cQueue *oldQueue = gQueue;

	int ended = 0;
	int notCounted = 0;
	int countedAsRender = 0;
	{
		cQueue queue(
			gMainInterface, folder + QDir::separator() + "queue.fractlist", queueFolder, nullptr);
		gQueue = &queue;
		gPar->Set("default_image_path", imageFolder);
		queue.Append(par, parFractal, std::make_shared<cAnimationFrames>(),
			std::make_shared<cKeyframes>(), cQueue::queue_STILL);

		std::shared_ptr<cImage> image(new cImage(16, 16));
		cRenderQueue renderQueue(image);
		QObject::connect(&renderQueue, &cRenderQueue::updateProgressAndStatus,
			[&](const QString &, const QString &progressText)
			{
				// this is emitted after saving
				if (progressText != QObject::tr("Queue Done")) return;
				ended++;
				if (cRenderJob::GetRunningJobCount() == 0) notCounted++;
				// thumbnails are rendered when there are not too many other renders
				if (cRenderJob::GetRunningRenderCount() > 0) countedAsRender++;
			});
		renderQueue.slotRenderQueue();
	}
	gPar->Set("default_image_path", oldImageFolder);
	gQueue = oldQueue;

	QVERIFY(!QDir(imageFolder).entryList({"*.png"}).isEmpty());
	QCOMPARE(ended, 1);
	QVERIFY2(notCounted == 0, "the application can quit before the image of the queue is saved");
	QCOMPARE(cRenderJob::GetRunningJobCount(), 0);

	QCOMPARE(countedAsRender, 0);

	// the counter is changed by several threads
	std::vector<std::thread> threads;
	for (int t = 0; t < 8; t++)
	{
		threads.emplace_back(
			[]()
			{
				for (int i = 0; i < 100000; i++)
					const cRenderJob::cRunningQueue runningQueue;
			});
	}
	for (std::thread &thread : threads)
		thread.join();
	QCOMPARE(cRenderJob::GetRunningJobCount(), 0);

	// a render in its own thread counts from the launch, not first when the thread runs
	std::shared_ptr<cImage> image(new cImage(16, 16));
	bool stopRequest = false;
	cRenderJob *renderJob = new cRenderJob(par, parFractal, image, 1, &stopRequest);
	cRenderingConfiguration config;
	config.DisableNetRender();
	QVERIFY(renderJob->Init(cRenderJob::still, config));
	QCOMPARE(cRenderJob::GetRunningJobCount(), 0);

	QThread thread;
	renderJob->moveToThread(&thread);
	int countedAtStart = 0;
	// connected before slotExecute(), so it runs in the new thread when the render hasn't started
	QObject::connect(
		&thread, &QThread::started, renderJob,
		[&]() { countedAtStart = cRenderJob::GetRunningJobCount(); }, Qt::DirectConnection);
	QObject::connect(&thread, SIGNAL(started()), renderJob, SLOT(slotExecute()));
	QObject::connect(renderJob, SIGNAL(finished()), &thread, SLOT(quit()), Qt::DirectConnection);
	QObject::connect(renderJob, SIGNAL(finished()), renderJob, SLOT(deleteLater()));
	renderJob->StartInThread(&thread);
	// with OpenCL and a busy computer the kernel alone can take a minute
	QVERIFY(thread.wait(240000));
	QCOMPARE(countedAtStart, 1);
	QCOMPARE(cRenderJob::GetRunningJobCount(), 0);

	// a job which never runs doesn't count any more when it's deleted, and a waiting job isn't
	// a render for the thumbnails
	{
		cRenderJob notStarted(par, parFractal, image, 1, &stopRequest);
		notStarted.CountAsWaiting();
		QCOMPARE(cRenderJob::GetRunningJobCount(), 1);
		QCOMPARE(cRenderJob::GetRunningRenderCount(), 0);
	}
	QCOMPARE(cRenderJob::GetRunningJobCount(), 0);
}
