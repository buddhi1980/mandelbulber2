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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * TODO: description
 */

#include "netrender_file_receiver.hpp"

#include <QDebug>
#include <QDir>

#include "initparameters.hpp"
#include "system_directories.hpp"

namespace
{
// True when name can be used as a single file or folder name, so that appending it to a folder
// cannot leave that folder.
bool IsPlainPathComponent(const QString &name)
{
	if (name.isEmpty() || name == "." || name == "..") return false;
	return !name.contains(QChar('/')) && !name.contains(QChar('\\'));
}
} // namespace

cNetRenderFileReceiver::cNetRenderFileReceiver(QObject *parent) : QObject(parent) {}

cNetRenderFileReceiver::~cNetRenderFileReceiver() = default;

/**
 * Check if any file sent by a client is still being received.
 * Used by the server to know that the animation is not really finished yet: the clients
 * confirm a rendered frame before its image files have been transferred completely.
 */
bool cNetRenderFileReceiver::IsReceiving() const
{
	for (auto it = fileInfos.constBegin(); it != fileInfos.constEnd(); ++it)
	{
		if (it.value().receivingStarted) return true;
	}
	return false;
}

void cNetRenderFileReceiver::ForgetClient(int connectionId)
{
	const sFileInfo fileInfo = fileInfos.take(connectionId);
	if (fileInfo.receivingStarted)
	{
		qCritical() << "NetRender - image was not received completely:" << fileInfo.fileName;
		QFile::remove(fileInfo.fullFilePathInCache);
	}
}

void cNetRenderFileReceiver::ForgetAll()
{
	const QList<int> connectionIds = fileInfos.keys();
	for (int connectionId : connectionIds)
		ForgetClient(connectionId);
}

void cNetRenderFileReceiver::ReceiveHeader(int connectionId, qint64 _size, QString _fileName)
{
	if (!fileInfos.contains(connectionId)) fileInfos.insert(connectionId, sFileInfo());

	QString receivedFileName = _fileName;

	QString dirName;

	if (receivedFileName.left(4) == "DIR[")
	{
		int posOfBracket = receivedFileName.indexOf("]");
		dirName = receivedFileName.mid(4, posOfBracket - 1 - 3);
		receivedFileName = receivedFileName.mid(posOfBracket + 1);
	}

	int firstDash = receivedFileName.indexOf('_');
	QString fileName = receivedFileName.mid(firstDash + 1);

	// fileName and dirName come from the client and are appended to the NetRender folder here and
	// to the destination folder in ReceiveChunk(), so both have to stay a single path component
	if (!IsPlainPathComponent(fileName) || (!dirName.isEmpty() && !IsPlainPathComponent(dirName)))
	{
		qCritical() << "ReceiveHeader(): Rejected file name" << _fileName;
		ForgetClient(connectionId); // the data which follow don't belong to the previous file
		return;
	}

	QString fullFilePath =
		systemDirectories.GetNetrenderFolder() + QDir::separator() + dirName + fileName;

	QFile file(fullFilePath);
	if (file.open(QIODevice::WriteOnly))
	{
		sFileInfo fileInfo;

		fileInfo.fileSize = _size;
		fileInfo.receivingStarted = true;
		fileInfo.dirName = dirName;
		fileInfo.chunkIndex = 0;
		fileInfo.fileName = fileName;
		fileInfo.fullFilePathInCache = fullFilePath;

		fileInfos[connectionId] = fileInfo;

		file.close();
	}
	else
	{
		qCritical() << "Can't open file for write to NetRender cache " << fullFilePath;
	}
}

void cNetRenderFileReceiver::ReceiveChunk(int connectionId, int chunkIndex, QByteArray data)
{
	if (fileInfos.contains(connectionId))
	{
		sFileInfo fileInfo = fileInfos[connectionId];
		if (chunkIndex == fileInfo.chunkIndex + 1)
		{
			qint64 bytesLeft =
				fileInfo.fileSize - fileInfo.chunkIndex * cNetRenderFileReceiver::CHUNK_SIZE;
			qint64 expectedChunkSize = qMin(bytesLeft, cNetRenderFileReceiver::CHUNK_SIZE);
			if (data.size() == expectedChunkSize)
			{
				QFile file(fileInfo.fullFilePathInCache);

				if (file.open(QIODevice::Append))
				{
					file.write(data);
					file.close();
					fileInfo.chunkIndex++;
				}
				else
				{
					qCritical() << "Can't open file for write to NetRender cache "
											<< fileInfo.fullFilePathInCache;
				}

				// last chunk
				if (bytesLeft == expectedChunkSize)
				{
					fileInfo.receivingStarted = false;

					QString destFileName;
					const QString destinationDir = gPar->Get<QString>(destinationDirParameter);

					if (fileInfo.dirName.isEmpty())
					{
						destFileName = destinationDir + fileInfo.fileName;
					}
					else
					{
						QDir dir(destinationDir);
						if (dir.exists())
						{
							if (!dir.exists(fileInfo.dirName))
							{
								dir.mkdir(fileInfo.dirName);
							}
						}
						destFileName =
							destinationDir + fileInfo.dirName + QDir::separator() + fileInfo.fileName;
					}

					file.copy(destFileName);
					file.remove();
				}
			}
			else
			{
				qCritical() << "ReceiveChunk(): Wrong chunk size" << data.size() << expectedChunkSize;
			}
		}
		else
		{
			qCritical() << "ReceiveChunk(): Wrong chunk index" << chunkIndex;
		}

		fileInfos[connectionId] = fileInfo;
	}
	else
	{
		qCritical() << "ReceiveChunk(): Unknown client" << connectionId;
	}
}
