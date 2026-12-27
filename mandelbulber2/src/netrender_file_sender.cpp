/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2019-20 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Sebastian Jennen (jenzebas@gmail.com)
 *
 * NetrenderFileSender class - watches for transmissable files on the client to
 * send to the server
 */

#include "netrender_file_sender.hpp"

#include <cmath>

#include <QDebug>
#include <QDir>

#include "system_directories.hpp"

cNetRenderFileSender::cNetRenderFileSender(QObject *parent) : QObject(parent)
{
	actualFileSize = 0;
	actualChunkIndex = 0;
	actualNumberOfChunks = 0;
	sendingInProgress = false;
	lastChunk = false;
	retryTimer.setSingleShot(true);
	retryTimer.setInterval(1000);
	connect(&retryTimer, &QTimer::timeout, this, &cNetRenderFileSender::SendAgain);
}

void cNetRenderFileSender::ClearState()
{
	retryTimer.stop();
	fileQueue.clear();
	if (actualFile.isOpen()) actualFile.close();
	actualFileName.clear();
	actualFileSize = 0;
	actualNumberOfChunks = 0;
	sendingInProgress = false;
	lastChunk = false;
}

cNetRenderFileSender::~cNetRenderFileSender() = default;

void cNetRenderFileSender::AddFileToQueue(QString filename)
{
	fileQueue.enqueue(filename);

	if (!sendingInProgress) SendNextFile();
}

void cNetRenderFileSender::SendNextFile()
{
	sendingInProgress = false;
	if (fileQueue.isEmpty()) return;
	attempt = 1;
	sendFileOverNetrender(fileQueue.dequeue());
}

void cNetRenderFileSender::SendAgain()
{
	attempt++;
	sendFileOverNetrender(actualFileName);
}

void cNetRenderFileSender::AcknowledgeReceived(bool received)
{
	if (!sendingInProgress || retryTimer.isActive()) return;

	if (!isReadable)
	{
		SendNextFile();
	}
	else if (!received)
	{
		actualFile.close();
		if (attempt < MAX_ATTEMPTS)
		{
			retryTimer.start();
		}
		else
		{
			// the server gives the frame to somebody else
			qCritical() << "NetRender - the server could not save the image" << actualFileName;
			SendNextFile();
		}
	}
	else if (lastChunk)
	{
		// the server has saved the whole file, so it is no longer needed here
		actualFile.remove();
		SendNextFile();
	}
	else
	{
		SendDataChunk();
	}
}

QString cNetRenderFileSender::NameForHeader(const QString &fileName)
{
	// extract name of folder for image layers
	QString nameWithoutNetRenderFolder = fileName;
	nameWithoutNetRenderFolder.remove(systemDirectories.GetNetrenderFolder() + QDir::separator());

	const QString onlyFileName = QFileInfo(fileName).fileName();
	QString separateFolderName = nameWithoutNetRenderFolder;
	separateFolderName.remove(onlyFileName);
	if (separateFolderName.length() <= 1) return onlyFileName;

	// encapsulation of name of folder
	separateFolderName = separateFolderName.mid(0, separateFolderName.length() - 1);
	return QString("DIR[%1]%2").arg(separateFolderName).arg(onlyFileName);
}

void cNetRenderFileSender::sendFileOverNetrender(const QString &fileName)
{
	actualFileName = fileName;
	actualFile.setFileName(fileName);
	actualFileSize = actualFile.size();
	isReadable = actualFileSize > 0 && actualFile.open(QIODevice::ReadOnly);
	if (!isReadable)
	{
		// the size 0 tells the server that this image of the frame is missing
		qCritical() << "Cannot open file to send via NetRender" << fileName;
		actualFileSize = 0;
	}
	actualNumberOfChunks = ceil(actualFileSize / cNetRenderFileSender::CHUNK_SIZE);
	actualChunkIndex = 0;
	sendingInProgress = true;
	lastChunk = false;
	emit NetRenderSendHeader(actualFileSize, NameForHeader(fileName));
}

void cNetRenderFileSender::SendDataChunk()
{
	if (actualFile.isOpen())
	{
		qint64 bytesLeft = actualFileSize - actualChunkIndex * cNetRenderFileSender::CHUNK_SIZE;
		qint64 bytesToRead = qMin(cNetRenderFileSender::CHUNK_SIZE, bytesLeft);
		QByteArray data = actualFile.read(bytesToRead);
		actualChunkIndex++;
		emit NetRenderSendChunk(actualChunkIndex, data);

		if (bytesLeft == bytesToRead)
		{
			lastChunk = true;
			actualFile.close();
		}
	}
	else
	{
		qCritical() << "File is no longer open" << actualFileName;
		sendingInProgress = false;
	}
}
