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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com), Sebastian Jennen (jenzebas@gmail.com)
 *
 * NetrenderClient class - Networking class for client specific command and payload communication
 */

#ifndef MANDELBULBER2_SRC_NETRENDER_CLIENT_HPP_
#define MANDELBULBER2_SRC_NETRENDER_CLIENT_HPP_

#include <QTcpServer>
#include <QTcpSocket>

#include "netrender_transport.hpp"

// forward declarations
struct sRenderData;
class cNetRenderFileSender;

class CNetRenderClient : public QObject
{
	Q_OBJECT
public:
	explicit CNetRenderClient(QObject *parent);
	~CNetRenderClient() override;
	void SetClient(QString address, qint32 portNo);
	void DeleteClient();

	// notify the server about the current client status
	void SendStatusToServer(netRenderStatus status);
	// get received textures
	QByteArray *GetTexture(const QString &textureName, int frameNo);
	// get line numbers which should be rendered first
	QVector<int> GetStartingPositions() { return startingPositions; }
	// send to server a list of numbers and image data of already rendered lines
	void SendRenderedLines(const QList<int> &lineNumbers, const QList<QByteArray> &lines);
	// get name of the connected server
	QString GetServerName() const { return serverName; }
	// notify server that frame was just rendered
	void ConfirmRenderedFrame(int frameIndex, int sizeOfToDoList);
	// request for file from server
	void RequestFileFromServer(QString filename, int frameIndex);
	// true while rendered images are still being sent to the server
	bool IsSendingFiles() const;
	// number of images that are still queued or being transferred to the server
	int FilesToSend() const;

private slots:
	// try to connect to server
	void TryServerConnect();
	// when client is disconnected from server
	void ServerDisconnected();
	// received data from server
	void ReceiveFromServer();
	// send file header
	void SendFileHeader(qint64 fileSize, QString nameWithoutPath);
	// send file data chunk
	void SendFileDataChunk(int chunkIndex, QByteArray data);
	// request for file from server
	void SlotRequestFileFromServer(QString filename, int frameIndex);

signals:
	// The client has been deleted
	void Deleted();
	// send list of rendered lines to cRenderer
	void ToDoListArrived(QList<int> done);
	// confirmation of data receive
	void AckReceived();
	// the status of the client has changed to this new status
	void changeClientStatus(netRenderStatus status);
	// notify about the current status
	void NotifyStatus();
	// a job with a still image has arrived; it can't be rendered here if OpenCL is used
	void StillImageArrived(bool openClUsed);
	// signal to update list of frames to render
	void UpdateFramesToDo(QList<int> listOfFrames);
	// add file to file sender queue
	void AddFileToSender(QString fileName);
	// request for file from server
	void SignalRequestFileFromServer(QString filename, int frameIndex);
	// stop rendering animation;
	void animationStopRequest();

private:
	void ProcessData();

	// Process methods
	void ProcessRequestVersion(sMessage *inMsg);
	void ProcessRequestStop(sMessage *inMsg);
	void ProcessRequestAskStatus(sMessage *inMsg);
	void ProcessRequestJob(sMessage *inMsg);
	void ProcessRequestRender(sMessage *inMsg);
	void ProcessRequestSetup(sMessage *inMsg);
	void ProcessRequestAck(sMessage *inMsg);
	void ProcessRequestKickAndKill(sMessage *inMsg);
	void ProcessRequestRenderAnimation(sMessage *inMsg);
	void ProcessRequestFramesToDo(sMessage *inMsg);
	void ProcessRequestReceivedFile(sMessage *inMsg);

	QTcpSocket *clientSocket;
	QTimer *reconnectTimer;
	QString address;
	QString serverName;
	qint32 portNo;
	sMessage msgFromServer;

	qint32 actualId;
	QVector<int> startingPositions;
	QList<int> framesToRender;
	QMap<QString, QByteArray> textures;
	cNetRenderFileSender *fileSender;

	bool fileReceived = false;
	QString requestedFileName;
	int frameIndexForRequestedFile = -1;
	// the current still image is rendered without this client, because it uses OpenCL
	bool notUsedForStillImage = false;
};

#endif /* MANDELBULBER2_SRC_NETRENDER_CLIENT_HPP_ */
