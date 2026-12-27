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
 * test of finding files in the queue folder which are not on the list
 */

#include <QtTest/QtTest>

#include "interface.hpp"
#include "queue.hpp"

// called by Test::settingsAuthorText()
void TestQueueOrphanedFiles(const QString &folder)
{
	const QString queueFolder = folder + QDir::separator() + "orphanQueue";
	cQueue queue(
		gMainInterface, folder + QDir::separator() + "orphans.fractlist", queueFolder, nullptr);

	const auto path = [&queueFolder](const QString &name)
	{ return queueFolder + QDir::separator() + name + ".fract"; };
	const auto writeFile = [](const QString &fileName, const QByteArray &content)
	{
		QFile file(fileName);
		return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
	};
	const QStringList names = {"still", "flight", "keyframe", "orphan"};
	for (const QString &name : names)
		QVERIFY(writeFile(path(name), "test"));
	const QString list =
		path("still") + " STILL\n" + path("flight") + " FLIGHT\n" + path("keyframe") + " KEYFRAME\n";
	const QString otherList = folder + QDir::separator() + "otherOrphans.fractlist";
	QVERIFY(writeFile(otherList, list.toUtf8()));
	queue.AppendList(otherList);
	QCOMPARE(queue.GetQueueSize(), 3);
	QTRY_COMPARE_WITH_TIMEOUT(int(queue.GetListFromFileSystem().size()), 4, 10000);

	// a file is on the list also when its entry is an animation
	QCOMPARE(queue.AddOrphanedFilesToList(), QStringList(path("orphan")));
	QCOMPARE(queue.GetQueueSize(), 4);

	QVERIFY(writeFile(path("second orphan"), "test"));
	QTRY_COMPARE_WITH_TIMEOUT(int(queue.GetListFromFileSystem().size()), 5, 10000);
	QCOMPARE(queue.RemoveOrphanedFiles(), QStringList(path("second orphan")));
	QVERIFY(!QFile::exists(path("second orphan")));
	for (const QString &name : names)
		QVERIFY2(QFile::exists(path(name)), name.toUtf8().constData());
}
