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
 * NetRender client gets files with names outside of the local code page
 */

#include <memory>

#include <QDir>
#include <QtTest/QtTest>

#include "netrender.hpp"

// called by Test::netRenderFileNameTraversal()
void TestNetRenderCacheNames(const QString &folder)
{
	// A client gets two different files whose names have only characters outside of the code page of
	// Windows. Converted to this code page both names are "?.txt".
	const QStringList fileNames = {folder + QDir::separator() + QChar(0x65E5) + ".txt",
		folder + QDir::separator() + QChar(0x6708) + ".txt"};
	for (int i = 0; i < 2; i++)
	{
		QFile file(fileNames[i]);
		QVERIFY(file.open(QIODevice::WriteOnly));
		file.write(QByteArray("file ") + QByteArray::number(i));
	}

	std::unique_ptr<cNetRender> server(new cNetRender(nullptr));
	std::unique_ptr<cNetRender> client(new cNetRender(nullptr));
	server->SetServer(5558);
	client->SetClient("127.0.0.1", 5558);
	QTRY_COMPARE_WITH_TIMEOUT(client->GetStatus(), netRenderSts_READY, 5000);

	QStringList received;
	QList<QByteArray> contents;
	for (const QString &fileName : fileNames)
	{
		QFile file(client->GetFileFromNetRender(fileName, 0));
		if (file.open(QIODevice::ReadOnly)) contents << file.readAll();
		received << file.fileName();
	}
	for (const QString &fileName : received)
		QFile::remove(fileName);
	QCOMPARE(contents, QList<QByteArray>({"file 0", "file 1"}));
}
