/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * test: a rejected NetRender client does not disturb the other clients
 */

#include "test.hpp"

#include <memory>

#include <QDataStream>
#include <QTcpSocket>

#include "netrender_server.hpp"
#include "netrender_transport.hpp"

void Test::netRenderRejectedClient()
{
	const int port = 5557;
	std::unique_ptr<cNetRenderServer> server(new cNetRenderServer(nullptr));
	server->SetServer(port);

	QTcpSocket rejected, other;
	rejected.connectToHost("127.0.0.1", port);
	QTRY_COMPARE(server->GetClientCount(), 1);
	other.connectToHost("127.0.0.1", port);
	QTRY_COMPARE(server->GetClientCount(), 2);
	QTRY_VERIFY(rejected.state() == QTcpSocket::ConnectedState);
	QTRY_VERIFY(other.state() == QTcpSocket::ConnectedState);

	// the first part of a message of the other client has arrived
	QByteArray data;
	{
		QTcpServer listener;
		QVERIFY(listener.listen(QHostAddress::LocalHost));
		QTcpSocket sender;
		sender.connectToHost("127.0.0.1", listener.serverPort());
		QTRY_VERIFY(listener.hasPendingConnections());
		QTcpSocket *receiver = listener.nextPendingConnection();
		sMessage message;
		message.command = netRenderCmd_WORKER;
		QDataStream stream(&message.payload, QIODevice::WriteOnly);
		const QByteArray name = "other client";
		stream << qint32(7) << qint32(name.size());
		stream.writeRawData(name.data(), name.size());
		QVERIFY(cNetRenderTransport::SendData(&sender, message, 0));
		QTRY_VERIFY(receiver->bytesAvailable() > sMessage::headerSize() + sMessage::crcSize());
		QTest::qWait(100);
		data = receiver->readAll();
	}
	const int firstPart = int(sMessage::headerSize()) + 1;
	other.write(data.left(firstPart));
	QTRY_COMPARE(server->GetClient(1).msg.command, qint32(netRenderCmd_WORKER));

	// the version of the first client doesn't match
	sMessage bad;
	bad.command = netRenderCmd_BAD;
	QVERIFY(cNetRenderTransport::SendData(&rejected, bad, 0));
	QTRY_COMPARE(server->GetClientCount(), 1);

	// the message of the other client has to be complete
	other.write(data.mid(firstPart));
	QTRY_COMPARE(server->GetWorkerCount(0), 7);
	QCOMPARE(server->GetClient(0).name, QString("other client"));

	rejected.disconnectFromHost();
	other.disconnectFromHost();
	QTRY_COMPARE(server->GetClientCount(), 0);
	server->DeleteServer();
}
