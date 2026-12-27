/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2015-20 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Netrender class - Networking class for command and payload communication
 */

#ifndef MANDELBULBER2_SRC_NETRENDER_HPP_
#define MANDELBULBER2_SRC_NETRENDER_HPP_

#include <atomic>

#include <QMutex>
#include <QTcpServer>
#include <QTcpSocket>

#include "fractal_container.hpp"
#include "netrender_client.hpp"
#include "netrender_server.hpp"
#include "netrender_transport.hpp"
#include "parameters.hpp"

// forward declarations
struct sRenderData;

class cNetRender : public QObject
{
	Q_OBJECT
public:
	explicit cNetRender(QObject *parent);
	~cNetRender() override;

	//--------------- enumerations ---------------------
public:
	enum typeOfDevice
	{
		netRenderDeviceType_CLIENT,
		netRenderDeviceType_SERVER,
		netRenderDevuceType_UNKNOWN
	};

	enum enumUiNetRenderMode
	{
		netRenderModeClient,
		netRenderModeServer
	};

	//----------------- public methods --------------------------
public:
	// ask if server is established
	bool IsServer() const { return deviceType == netRenderDeviceType_SERVER; }
	// ask if client is connected
	bool IsClient() const { return deviceType == netRenderDeviceType_CLIENT; }
	// initializing server
	void SetServer(qint32 _portNo);
	// deleting server
	void DeleteServer();
	// connecting client
	void SetClient(QString address, qint32 portNo);
	// deleting client
	void DeleteClient();

	// get status
	netRenderStatus GetStatus() const { return status; }
	// update status
	void SetStatus(netRenderStatus _status) { status = _status; }

	// check mutex and aquire lock, if available
	bool Block();
	// release the lock
	void Release() { isUsed = false; }

	//++++++++++++++++++ Server related  +++++++++++++++++
	// get client
	const sClient &GetClient(int index) { return netRenderServer->GetClient(index); }
	// get number of connected clients
	qint32 GetClientCount() const { return netRenderServer->GetClientCount(); }
	// get number of CPU cores for selected client
	qint32 GetWorkerCount(qint32 index) { return netRenderServer->GetWorkerCount(index); }
	// get total number of available CPUs
	qint32 getTotalWorkerCount() { return netRenderServer->getTotalWorkerCount(); }
	// get status of Client
	netRenderStatus GetClientStatus(int index);
	// in cli mode this method enables waiting for the clients before start of rendering
	bool WaitForAllClientsReady(double timeout)
	{
		return netRenderServer->WaitForAllClientsReady(timeout);
	}
	// wait until all images of the clients are saved, or until a client has returned frames which
	// nobody renders (they are false in reservedFrames);
	// framesStatus holds the per-frame "done" flags, timeoutMs limits the wait when a client
	// hangs; returns false when the wait was interrupted by a stop request or by the timeout
	bool WaitForClientsFinished(const QVector<bool> &framesStatus,
		const QVector<bool> &reservedFrames, const bool *stopRequest, int timeoutMs = 60000);
	// true while the server is still receiving image files from the clients
	bool IsReceivingFiles() const;
	void SetAnimation(bool isAnim) { isAnimation = isAnim; }
	bool IsAnimation() { return isAnimation; }

	//++++++++++++++++++ Client related  +++++++++++++++++
	// get name of the connected server
	QString GetServerName() const { return netRenderClient->GetServerName(); }
	// get line numbers which should be rendered first
	QVector<int> GetStartingPositions() const { return netRenderClient->GetStartingPositions(); }
	// get received textures
	QByteArray *GetTexture(const QString &textureName, int frameNo)
	{
		return netRenderClient->GetTexture(textureName, frameNo);
	}
	// wait until all rendered images were sent to the server; returns false on stop or timeout
	bool WaitForFilesSent(const bool *stopRequest, int timeoutMs = 60000);
	// A client renders one animation job at a time. A new job can arrive while the previous one is
	// still being stopped, so every job gets a number and waits for its turn.
	// register a job received from the server; all jobs before it are outdated
	int NewAnimationJob() { return awaitedAnimationJob = ++lastAnimationJob; }
	// wait for the end of the previous job; returns false when the job became outdated or was
	// stopped by the server in the meantime (then EndAnimationJob() must not be called)
	bool BeginAnimationJob(int job);
	void EndAnimationJob() { animationJobMutex.unlock(); }
	int GetRunningAnimationJob() const { return runningAnimationJob; }
	// false when the server has stopped the running job or has started another one; unlike the stop
	// flags it is not reset by the renderer
	bool IsAnimationJobCurrent() const { return runningAnimationJob == lastAnimationJob; }
	// tell the server that this client has rendered and sent everything
	void ReportAnimationJobFinished();

	// setting status test
	static QString GetStatusText(netRenderStatus displayStatus);
	// setting status color
	static QString GetStatusColor(netRenderStatus displayStatus);

	//---------------- private data -----------------
private:
	CNetRenderClient *netRenderClient;
	cNetRenderServer *netRenderServer;
	netRenderStatus status;
	typeOfDevice deviceType;
	bool isUsed;
	bool isAnimation;
	QMutex animationJobMutex;
	std::atomic<int> lastAnimationJob{0};
	std::atomic<int> runningAnimationJob{0};
	// Job which was received but has not started yet, 0 = none. Used only in the main thread.
	static constexpr int announcedJob = -1; // SETUP is here, the job itself not yet
	int awaitedAnimationJob{0};

	//------------------- public slots -------------------
public slots:
	//++++++++++++++++++ Server related  +++++++++++++++++
	// send parameters and textures to all clients and start rendering
	void SetCurrentJob(std::shared_ptr<const cParameterContainer> settings,
		std::shared_ptr<const cFractalContainer> fractal, QStringList listOfTextures);
	// send parameters and start rendering animation
	void SetCurrentAnimation(std::shared_ptr<const cParameterContainer> settings,
		std::shared_ptr<const cFractalContainer> fractal, bool isFlight);
	// send list of already rendered lines
	void SendToDoList(int clientIndex, const QList<int> &done); // send list of already rendered lines
	// send message to all clients to stop rendering
	void StopAllClients();
	// send client id and list of list of lines to render at the beginning to selected client
	void SendSetup(int clientIndex, const QList<int> &_startingPositions);
	// kicks and kills a client (can be used if client is hanging)
	void KickAndKillClient(int clientIndex);
	// set the identification of the current render job
	void SetCurrentRenderId(qint32 actualId);
	// send numbers of next frames to render
	void SendFramesToDoList(int clientIndex, QList<int> frameNumbers);

	//++++++++++++++++++ Client related  +++++++++++++++++
	// send to server a list of numbers and image data of already rendered lines
	void SendRenderedLines(const QList<int> &lineNumbers, const QList<QByteArray> &lines);
	// notify the server about client status change
	void NotifyStatus();
	// notify server that frame was just rendered
	// nothing is sent when the server has started another job in the meantime
	void ConfirmRenderedFrame(int frameIndex, int sizeOfToDoList, int job);
	// send the image of a rendered frame to the server
	void SendRenderedFile(const QString &fileName, int job);
	// get file from NetRender cache or from server (returns file path in cache)
	QString GetFileFromNetRender(QString requiredFileName, int frameIndex);

	//------------------- private slots ------------------
private slots:
	// received client status changed
	void clientStatusChanged(netRenderStatus _status);
	// received server status changed
	void serverStatusChanged(netRenderStatus _status);
	// received data on client connection
	void ClientsHaveChanged();
	// Reset the device type after client or server has been deleted
	void ResetDeviceType();

signals:
	//++++++++++++++++ Server related ++++++++++++++++
	// request to update table of clients
	void ClientsChanged();
	void ClientsChangedRow(int i);
	void ClientsChangedCell(int i, int j);
	// send data of newly rendered lines to cRenderer
	void NewLinesArrived(QList<int> lineNumbers, QList<QByteArray> lines);
	// signal to animation about finished frame
	void FinishedFrame(int clientIndex, int frameIndex, int sizeOfToDoList);
	void FrameSaved(int frameIndex);
	void FramesReturned(QList<int> frames);
	// add file to file sender queue
	void AddFileToSender(QString fileName);

	//++++++++++++++++ Client related ++++++++++++++++
	// send list of rendered lines to cRenderer
	void ToDoListArrived(QList<int> done);
	// confirmation of data receive
	void AckReceived();
	// signal to update list of frames to render
	void UpdateFramesToDo(QList<int> listOfFrames);
	// stop rendering animation;
	void animationStopRequest();

	void NewStatusClient();
	void NewStatusServer();
};

extern cNetRender *gNetRender;

#endif /* MANDELBULBER2_SRC_NETRENDER_HPP_ */
