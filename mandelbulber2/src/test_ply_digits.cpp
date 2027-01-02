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
 * Test of the vertex positions in ASCII PLY files
 */

#include <memory>
#include <vector>

#include <QtTest>

#include "file_mesh.hpp"

void TestPlyDigits();

void TestPlyDigits()
{
	QTemporaryDir folder;
	QVERIFY(folder.isValid());
	const QString fileName = folder.filePath("digits.ply");

	// a small mesh far away from the origin needs more than 6 digits
	std::vector<double> vertices = {1234.5678901234567, -0.1, 1.0 / 3.0, 1234.5678901244567, 2.0,
		-1.0e-12, 1234.5678901254567, 1.0e20, 0.0};
	std::vector<long long> polygons = {0, 1, 2};
	std::vector<sRGB8> colors(3, sRGB8(1, 2, 3));

	const MeshFileSave::structSaveMeshConfig config(MeshFileSave::MESH_FILE_TYPE_PLY,
		{MeshFileSave::MESH_CONTENT_GEOMETRY}, MeshFileSave::MESH_ASCII);
	const std::unique_ptr<MeshFileSave> meshFile(MeshFileSave::create(
		fileName, config, MeshFileSave::structSaveMeshData(&vertices, &polygons, &colors)));
	meshFile->SaveMesh();

	QFile file(fileName);
	QVERIFY(file.open(QIODevice::ReadOnly));
	const QByteArray text = file.readAll();
	const QByteArray endOfHeader("end_header\n");
	const int start = int(text.indexOf(endOfHeader));
	QVERIFY(start >= 0);
	const QList<QByteArray> lines = text.mid(start + endOfHeader.size()).split('\n');
	QVERIFY(lines.size() >= 3);
	for (int i = 0; i < 3; i++)
	{
		const QList<QByteArray> words = lines.at(i).split(' ');
		QVERIFY(words.size() >= 3);
		for (int k = 0; k < 3; k++)
		{
			// exactly the same value, QCOMPARE would accept a small difference
			QVERIFY2(words.at(k).toDouble() == vertices[i * 3 + k], lines.at(i).constData());
		}
	}
}
