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
 * NetRender client doesn't wait when it can't save a received file
 */

#include <memory>

#include <QElapsedTimer>
#include <QTimer>
#include <QtTest/QtTest>

#include "netrender.hpp"
#include "system_data.hpp"
#include "system_directories.hpp"
#include "test.hpp"

void Test::netRenderCacheWriteError()
{
	if (IsBenchmarking()) return;
	const QString fileName = testFolder() + QDir::separator() + "texture.png";
	QFile file(fileName);
	QVERIFY(file.open(QIODevice::WriteOnly));
	file.write("test texture");
	file.close();

	std::unique_ptr<cNetRender> server(new cNetRender(this));
	std::unique_ptr<cNetRender> client(new cNetRender(this));
	server->SetServer(5559);
	client->SetClient("127.0.0.1", 5559);
	QTRY_COMPARE_WITH_TIMEOUT(client->GetStatus(), netRenderSts_READY, 5000);

	// nothing can be saved in a folder which doesn't exist
	const QString oldDirectory = systemDirectories.GetDataDirectoryHidden();
	systemDirectories.SetDataDirectoryHidden(
		testFolder() + QDir::separator() + "missing" + QDir::separator());

	// ends the waiting if the client doesn't notice the error
	QTimer stopTimer;
	connect(&stopTimer, &QTimer::timeout, this, []() { systemData.globalStopRequest = true; });
	stopTimer.start(10000);
	QElapsedTimer elapsed;
	elapsed.start();
	const QString received = client->GetFileFromNetRender(fileName, -1);
	const qint64 time = elapsed.elapsed();
	stopTimer.stop();
	systemData.globalStopRequest = false;
	systemDirectories.SetDataDirectoryHidden(oldDirectory);

	QVERIFY(!QFile::exists(received));
	QVERIFY2(time < 9000, "the client waits although the server sent the file");
}
