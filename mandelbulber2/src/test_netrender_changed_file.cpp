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
 * NetRender client gets files again which have changed on the server
 */

#include <memory>

#include <QElapsedTimer>
#include <QImage>
#include <QtTest/QtTest>

#include "interface.hpp"
#include "netrender.hpp"
#include "system_directories.hpp"
#include "texture.hpp"

// called by Test::netRenderCacheCleanup()
void TestNetRenderChangedFile(const QString &folder)
{
	const QString textureFile = folder + "changed.png";
	const QString soundFile = folder + "changed.wav";
	const auto writeFiles = [&](int size, const QByteArray &sound)
	{
		QImage image(size, size, QImage::Format_RGB888);
		image.fill(Qt::red);
		QFile file(soundFile);
		return image.save(textureFile) && file.open(QIODevice::WriteOnly)
					 && file.write(sound) == sound.size();
	};
	QVERIFY(writeFiles(4, "first"));

	std::unique_ptr<cNetRender> server(new cNetRender(nullptr));
	std::unique_ptr<cNetRender> client(new cNetRender(nullptr));
	server->SetServer(5560);
	client->SetClient("127.0.0.1", 5560);
	QTRY_COMPARE_WITH_TIMEOUT(client->GetStatus(), netRenderSts_READY, 5000);

	// the client has its own empty cache, and textures are loaded through it
	const QString oldDirectory = systemDirectories.GetDataDirectoryHidden();
	cNetRender *const oldNetRender = gNetRender;
	systemDirectories.SetDataDirectoryHidden(folder);
	QDir().mkpath(systemDirectories.GetNetrenderFolder());
	gNetRender = client.get();

	const auto startJob = [&](int number)
	{
		server->SetCurrentRenderId(1000 + number);
		server->SendSetup(0, {number});
		return QTest::qWaitFor(
			[&]() { return client->GetStartingPositions() == QVector<int>{number}; }, 5000);
	};
	const auto textureWidth = [&]()
	{ return cTexture(textureFile, cTexture::doNotUseMipmaps, 0, true, true).Width(); };
	const auto sound = [&]()
	{
		QFile file(client->GetFileFromNetRender(soundFile, -1));
		return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("nothing");
	};

	QSignalSpy requests(
		client->findChild<CNetRenderClient *>(), &CNetRenderClient::SignalRequestFileFromServer);

	// several frames of one job, the files change in between
	bool ok = startJob(1);
	QVector<int> widths;
	QList<QByteArray> sounds;
	for (int frame = 0; ok && frame < 3; frame++)
	{
		widths << textureWidth();
		sounds << sound();
		if (frame == 0) ok = writeFiles(8, "second");
	}
	const int requestsOfJob1 = requests.count();

	ok = ok && startJob(2);
	if (ok) widths << textureWidth();
	if (ok) sounds << sound();
	const int requestsOfJob2 = requests.count() - requestsOfJob1;

	// the server doesn't have the files any more
	ok = ok && QFile::remove(textureFile) && QFile::remove(soundFile) && startJob(3);
	QElapsedTimer timer;
	timer.start();
	if (ok) widths << textureWidth();
	if (ok) sounds << sound();

	// the server is gone after the start of a job
	ok = ok && startJob(4);
	const bool oldStopRequest = gMainInterface->stopRequest;
	server.reset();
	ok = ok && QTest::qWaitFor([&]() { return client->GetStatus() != netRenderSts_READY; }, 5000);
	if (ok) sounds << sound();
	const qint64 time = timer.elapsed();
	gMainInterface->stopRequest = oldStopRequest;

	gNetRender = oldNetRender;
	systemDirectories.SetDataDirectoryHidden(oldDirectory);

	QVERIFY(ok);
	qInfo() << "texture widths" << widths << "sounds" << sounds << "requests" << requestsOfJob1
					<< requestsOfJob2;
	QCOMPARE(widths, QVector<int>({4, 4, 4, 8, 8}));
	QCOMPARE(sounds, QList<QByteArray>({"first", "first", "first", "second", "second", "second"}));
	QCOMPARE(requestsOfJob1, 2);
	QCOMPARE(requestsOfJob2, 2);
	QVERIFY2(time < 10000, "the client waits although it can't get an answer");
}
