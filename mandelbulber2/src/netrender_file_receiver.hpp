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

#ifndef MANDELBULBER2_SRC_NETRENDER_FILE_RECEIVER_HPP_
#define MANDELBULBER2_SRC_NETRENDER_FILE_RECEIVER_HPP_

#include <QMap>
#include <QObject>
#include <QString>

class cNetRenderFileReceiver : public QObject
{
	Q_OBJECT
	const qint64 CHUNK_SIZE = 1024 * 1024;

public:
	cNetRenderFileReceiver(QObject *parent = nullptr);
	~cNetRenderFileReceiver() override;

	// true while a file sent by any client is still being received
	bool IsReceiving() const;
	bool IsReceiving(int connectionId) const { return fileInfos.contains(connectionId); }

	// drops unfinished files, for example when the client has disconnected
	void ForgetClient(int connectionId);
	void ForgetAll();

	// name of the parameter with the folder where the received frames are saved
	// (anim_keyframe_dir or anim_flight_dir, depending on the animation being rendered)
	void SetDestinationDirParameter(const QString &parameterName)
	{
		destinationDirParameter = parameterName;
	}

	// both return false when the data could not be saved; then the client has to send the whole
	// file again
	bool ReceiveHeader(int connectionId, qint64 size, const QString &fileName);
	bool ReceiveChunk(int connectionId, int chunkIndex, const QByteArray &data);

private:
	struct sFileInfo
	{
		QString fileName;
		QString fullFilePathInCache;
		QString dirName;
		qint64 fileSize;
		int chunkIndex = 0;
	};

	bool SaveToDestination(const sFileInfo &fileInfo) const;

	// only files which are not complete yet
	QMap<int, sFileInfo> fileInfos;
	QString destinationDirParameter = "anim_keyframe_dir";
};

#endif /* MANDELBULBER2_SRC_NETRENDER_FILE_RECEIVER_HPP_ */
