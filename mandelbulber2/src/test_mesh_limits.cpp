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
 * test of the volume which is exported as a mesh
 */

#include <QtTest/QtTest>

#include <QTemporaryDir>

#include "initparameters.hpp"
#include "mesh_export.hpp"
#include "parameters.hpp"

// called by Test::ensureFileExtension()
void TestMeshLimits();

void TestMeshLimits()
{
	QTemporaryDir folder;
	QVERIFY(folder.isValid());
	const QString fileName = folder.filePath("mesh.ply");

	// a box inside of the fractal: the mesh has to end at the limits on all sides
	const cParameterContainer oldParameters = *gPar;
	gPar->Set("opencl_enabled", false);
	gPar->Set("limits_enabled", true);
	gPar->Set("constant_DE_threshold", true);
	gPar->Set("DE_thresh", 0.001);
	const MeshFileSave::structSaveMeshConfig config(MeshFileSave::MESH_FILE_TYPE_PLY,
		{MeshFileSave::MESH_CONTENT_GEOMETRY}, MeshFileSave::MESH_ASCII);
	const CVector3 limitMin(-0.2, -0.1, -0.15);
	const CVector3 limitMax(0.2, 0.3, 0.05);
	{
		cMeshExport meshExport(10, 10, 10, limitMin, limitMax, fileName, 100, config);
		meshExport.ProcessVolume();
	}
	*gPar = oldParameters;

	QFile file(fileName);
	QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
	int numberOfVertices = 0;
	QString line;
	while (!file.atEnd() && line != "end_header")
	{
		line = QString::fromLatin1(file.readLine()).trimmed();
		if (line.startsWith("element vertex")) numberOfVertices = line.section(' ', 2, 2).toInt();
	}
	QVERIFY(numberOfVertices > 0);
	CVector3 lowest(1e10, 1e10, 1e10);
	CVector3 highest(-1e10, -1e10, -1e10);
	for (int i = 0; i < numberOfVertices; i++)
	{
		const QStringList numbers = QString::fromLatin1(file.readLine()).simplified().split(' ');
		QVERIFY(numbers.size() >= 3);
		const CVector3 vertex(numbers[0].toDouble(), numbers[1].toDouble(), numbers[2].toDouble());
		lowest = CVector3(qMin(lowest.x, vertex.x), qMin(lowest.y, vertex.y), qMin(lowest.z, vertex.z));
		highest =
			CVector3(qMax(highest.x, vertex.x), qMax(highest.y, vertex.y), qMax(highest.z, vertex.z));
	}
	const QString info =
		QString("mesh from %1 to %2")
			.arg(QString::fromStdString(lowest.Debug()), QString::fromStdString(highest.Debug()));
	// the size of a cell is 0.04
	QVERIFY2((lowest - limitMin).Length() < 0.02, qPrintable(info));
	QVERIFY2((highest - limitMax).Length() < 0.02, qPrintable(info));
}
