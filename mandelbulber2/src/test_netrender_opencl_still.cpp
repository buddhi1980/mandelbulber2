/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * NetRender client with OpenCL gets a job with a still image
 */

#include <memory>

#include <QTcpServer>
#include <QtTest/QtTest>

#include "fractal_container.hpp"
#include "global_data.hpp"
#include "initparameters.hpp"
#include "netrender.hpp"
#include "opencl_global.h"
#include "parameters.hpp"

// called by Test::netRenderFileDestination()
void TestNetRenderStillImageWithOpenCl()
{
	if (!gOpenCl) return; // built without OpenCL

	const cParameterContainer oldPar = *gPar;
	const int clientWidth = gPar->Get<int>("image_width");

	std::shared_ptr<cParameterContainer> serverPar(new cParameterContainer(*gPar));
	serverPar->Set("image_width", clientWidth + 16);
	serverPar->Set("opencl_mode", 3);

	serverPar->Set("opencl_enabled", false);
	const bool usedWhenDisabled = cNetRender::IsOpenClUsed(serverPar);
	serverPar->Set("opencl_enabled", true);
	const bool usedWhenEnabled = cNetRender::IsOpenClUsed(serverPar);
	serverPar->Set("opencl_mode", 0);
	const bool usedWithModeNone = cNetRender::IsOpenClUsed(serverPar);
	serverPar->Set("opencl_mode", 3);

	std::unique_ptr<cNetRender> server(new cNetRender(nullptr));
	std::unique_ptr<cNetRender> client(new cNetRender(nullptr));
	QTcpServer freePort;
	QVERIFY(freePort.listen(QHostAddress::LocalHost));
	const int port = freePort.serverPort();
	freePort.close();
	server->SetServer(port);
	client->SetClient("127.0.0.1", port);
	QTRY_COMPARE_WITH_TIMEOUT(server->GetClientCount(), 1, 5000);
	QTRY_COMPARE_WITH_TIMEOUT(server->GetClientStatus(0), netRenderSts_READY, 5000);

	QList<netRenderStatus> statuses;
	const auto connection = QObject::connect(client.get(), &cNetRender::NewStatusClient, client.get(),
		[&statuses, &client]() { statuses.append(client->GetStatus()); });

	gPar->Set("opencl_enabled", true);
	server->SetCurrentRenderId(1234);
	server->SendSetup(0, QList<int>({0}));
	server->SetCurrentJob(serverPar, gParFractal, QStringList());
	QTest::qWait(1000);

	const netRenderStatus statusDuringImage = server->GetClientStatus(0);
	server->StopAllClients(); // end of the image
	QTest::qWait(500);
	QObject::disconnect(connection); // the status changes again when the client is deleted

	const int widthAfterJob = gPar->Get<int>("image_width");
	const bool openClAfterJob = gPar->Get<bool>("opencl_enabled");
	*gPar = oldPar;

	QVERIFY(!usedWhenDisabled);
	QVERIFY(usedWhenEnabled);
	QVERIFY(!usedWithModeNone);

	// the client has got the job, doesn't render it, tells the server why and is ready for the next
	// one
	QCOMPARE(statuses,
		QList<netRenderStatus>({netRenderSts_WORKING, netRenderSts_OPENCL, netRenderSts_READY}));
	QCOMPARE(statusDuringImage, netRenderSts_OPENCL);
	QCOMPARE(server->GetClientStatus(0), netRenderSts_READY);
	QCOMPARE(widthAfterJob, clientWidth);
	QVERIFY(openClAfterJob); // OpenCL is never switched off for the user
}
