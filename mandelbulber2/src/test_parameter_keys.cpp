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
 * test of keys which change the values of parameters
 */

#include <QtTest/QtTest>

#include "initparameters.hpp"
#include "parameters.hpp"

#include "qt/parameter_keys.h"

// called by Test::settingsFramesColumns()
void TestParameterKeys()
{
	std::shared_ptr<cParameterContainer> params(new cParameterContainer);
	params->SetContainerName("main");
	InitParams(params);
	QCOMPARE(params->Get<QString>("parameter_keys"), QString());

	const auto key = [](const QString &text)
	{ return QKeySequence(text, QKeySequence::PortableText); };

	{
		cParameterKeys keys(nullptr, params);
		// characters which separate the values in the text and in the settings file
		keys.SetKeys({"main", "fov", key("|"), key("Ctrl+,")});
		keys.SetKeys({"fractal0", "camera_x", key(";"), QKeySequence()});
		keys.SetKeys({"main", "DE_factor", key("F"), key("G")});
		keys.SetKeys({"main", "DE_factor", QKeySequence(), QKeySequence()}); // deleted
	}

	const QString text = params->Get<QString>("parameter_keys");
	QVERIFY(!text.contains(';'));
	QCOMPARE(cParameterKeys::FromText(text).size(), 2);
	QCOMPARE(cParameterKeys::ToText(cParameterKeys::FromText(text)), text);
	QVERIFY(cParameterKeys::FromText("damaged|main,fov").isEmpty());

	const cParameterKeys keys(nullptr, params);
	QCOMPARE(keys.GetKeys("main", "fov").up, key("|"));
	QCOMPARE(keys.GetKeys("main", "fov").down, key("Ctrl+,"));
	QCOMPARE(keys.GetKeys("fractal0", "camera_x").up, key(";"));
	QVERIFY(keys.GetKeys("fractal0", "camera_x").down.isEmpty());
	QVERIFY(keys.GetKeys("main", "camera_x").up.isEmpty());

	// keys which are already used are refused
	QCOMPARE(keys.UsedBy(key("R"), "main", "fov"), QString("key_render"));
	QCOMPARE(keys.UsedBy(key(";"), "main", "fov"), QString("camera_x"));
	QVERIFY(!keys.UsedBy(key("X"), "main", "fov").isEmpty());
	QVERIFY(keys.UsedBy(key("|"), "main", "fov").isEmpty()); // its own key
	QVERIFY(keys.UsedBy(key("F"), "main", "fov").isEmpty());
	params->Set("key_render", QString("F"));
	QCOMPARE(keys.UsedBy(key("F"), "main", "fov"), QString("key_render"));
}
