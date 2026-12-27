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
 * unit test for the marks of rendered lines when several threads set them
 */

#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

#include <QtTest/QtTest>

#include "scheduler.hpp"

namespace
{
// a server renders 8 lines of every 16 lines, and the others arrive from a client
bool AllLinesDoneWithClient()
{
	const int height = 4000;
	const int threads = 4;
	cScheduler scheduler(cRegion<int>(0, 0, 16, height), 1);
	for (int y = 0; y < height; y++)
	{
		if (y % 16 >= 8) scheduler.InitFirstLine(threads + 1, y);
	}

	auto firstLine = [](int i) { return height / threads * i / 16 * 16; };
	for (int i = 0; i < threads; i++)
		scheduler.InitFirstLine(i + 1, firstLine(i));

	std::vector<std::thread> workers;
	for (int i = 0; i < threads; i++)
	{
		workers.emplace_back(
			[&scheduler, firstLine, i]()
			{
				int y = firstLine(i);
				while (y >= 0)
					y = scheduler.NextLine(i + 1, y, false);
			});
	}
	for (int y = 0; y < height; y += 16)
	{
		QList<int> arrived;
		for (int i = 8; i < 16; i++)
			arrived.append(y + i);
		scheduler.MarkReceivedLines(arrived);
		std::this_thread::yield();
	}
	for (std::thread &worker : workers)
		worker.join();
	return scheduler.AllLinesDone();
}
} // namespace

// every line has to be reported once, also when it's finished while the list is being read
void TestSchedulerMarksInThreads()
{
	const int height = 4000;
	const int threads = 4;
	// the last part of the image comes from NetRender clients
	const int rendered = height / 4 * 3;

	for (int repeat = 0; repeat < 10; repeat++)
	{
		cScheduler scheduler(cRegion<int>(0, 0, 16, height), 1);
		// these lines belong to another computer until they arrive
		for (int y = rendered; y < height; y++)
			scheduler.InitFirstLine(threads + 1, y);
		for (int i = 0; i < threads; i++)
			scheduler.InitFirstLine(i + 1, rendered / threads * i);

		std::atomic<int> running(threads);
		std::vector<std::thread> workers;
		for (int i = 0; i < threads; i++)
		{
			workers.emplace_back(
				[&scheduler, &running, i]()
				{
					int y = rendered / threads * i;
					while (y >= 0)
						y = scheduler.NextLine(i + 1, y, false);
					--running;
				});
		}

		std::vector<int> reported(height, 0);
		int received = rendered;
		bool lastRead = false;
		while (!lastRead)
		{
			lastRead = running == 0 && received == height;
			QList<int> arrived;
			for (int i = 0; i < 10 && received < height; i++)
				arrived.append(received++);
			scheduler.MarkReceivedLines(arrived);
			const QList<int> lines = scheduler.GetLastRenderedLines();
			for (int y : lines)
				reported[y]++;
		}
		for (std::thread &worker : workers)
			worker.join();

		QCOMPARE(int(std::count(reported.begin(), reported.end(), 1)), height);
	}

	// a render ends only when all lines are done
	int unfinished = 0;
	for (int repeat = 0; repeat < 100; repeat++)
	{
		if (!AllLinesDoneWithClient()) unfinished++;
	}
	QCOMPARE(unfinished, 0);
}
