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
 * test of saving the list of the render queue
 */

#include <memory>
#include <thread>

#include <QtTest/QtTest>

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/locking.h>
#else
#include <csignal>

#include <sys/resource.h>
#endif

#include "interface.hpp"
#include "queue.hpp"

static QByteArray ContentOf(const QString &fileName)
{
	QFile file(fileName);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return QByteArray();
	return file.readAll();
}

static void WriteDirectly(const QString &fileName, const QByteArray &content)
{
	QFile file(fileName);
	QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
	QCOMPARE(file.write(content), qint64(content.size()));
}

// called by Test::settingsAuthorText()
void TestQueueListFile(const QString &folder)
{
	const QString listFile = folder + QDir::separator() + "test.fractlist";
	cQueue *oldQueue = gQueue;
	std::unique_ptr<cQueue> queue(
		new cQueue(gMainInterface, listFile, folder + QDir::separator() + "testQueue", nullptr));
	const auto append = [&queue, &folder](const QByteArray &lines)
	{
		const QString otherList = folder + QDir::separator() + "other.fractlist";
		WriteDirectly(otherList, lines);
		queue->AppendList(otherList);
	};
	append("first.fract STILL\nsecond.fract FLIGHT\n");
	const QByteArray oldContent = ContentOf(listFile);
	QVERIFY(oldContent.endsWith("first.fract STILL\nsecond.fract FLIGHT\n"));

	// the list can also be changed by another program, after it was saved by this one
	QTest::qWait(500);
	WriteDirectly(listFile, oldContent + "third.fract STILL\n");
	QTRY_COMPARE_WITH_TIMEOUT(queue->GetQueueSize(), 3, 10000);
	QTest::qWait(500);
	WriteDirectly(listFile, oldContent);
	QTRY_COMPARE_WITH_TIMEOUT(queue->GetQueueSize(), 2, 10000);
	QCOMPARE(ContentOf(listFile), oldContent);

	// saving which fails in the middle must not damage the list which was saved before
	const QByteArray longLine = QByteArray(2000, 'x') + ".fract STILL\n";
#ifdef Q_OS_WIN
	// another program uses the file: everything behind the first 1000 bytes can't be written
	int handle = -1;
	QCOMPARE(int(_wsopen_s(&handle, reinterpret_cast<const wchar_t *>(listFile.utf16()),
						 _O_RDWR | _O_BINARY, _SH_DENYNO, 0)),
		0);
	_lseek(handle, 1000, SEEK_SET);
	const bool locked = _locking(handle, _LK_NBLCK, 1000000) == 0;
	append(longLine);
	_lseek(handle, 1000, SEEK_SET);
	_locking(handle, _LK_UNLCK, 1000000);
	_close(handle);
	QVERIFY(locked);
#else
	// files can't be larger than 1000 bytes, like on a full disk
	rlimit oldLimit;
	QCOMPARE(getrlimit(RLIMIT_FSIZE, &oldLimit), 0);
	rlimit smallLimit = oldLimit;
	smallLimit.rlim_cur = 1000;
	WriteDirectly(folder + QDir::separator() + "long.fractlist", longLine);
	const auto oldHandler = signal(SIGXFSZ, SIG_IGN);
	QCOMPARE(setrlimit(RLIMIT_FSIZE, &smallLimit), 0);
	queue->AppendList(folder + QDir::separator() + "long.fractlist");
	setrlimit(RLIMIT_FSIZE, &oldLimit);
	signal(SIGXFSZ, oldHandler);
#endif
	QCOMPARE(ContentOf(listFile), oldContent);

	// the next save works again
	queue->RemoveFromList(
		cQueue::structQueueItem(QString("x").repeated(2000) + ".fract", cQueue::queue_STILL));
	append("third.fract KEYFRAME\n");
	QCOMPARE(ContentOf(listFile), oldContent + "third.fract KEYFRAME\n");

	// another program reads the list for a short time
	std::unique_ptr<QFile> reader(new QFile(listFile));
	QVERIFY(reader->open(QIODevice::ReadOnly));
	std::thread closeLater(
		[&reader]()
		{
			QThread::msleep(60);
			reader.reset();
		});
	append("fourth.fract STILL\n");
	closeLater.join();
	QVERIFY(ContentOf(listFile).endsWith("third.fract KEYFRAME\nfourth.fract STILL\n"));
	queue.reset();
	gQueue = oldQueue;
}
