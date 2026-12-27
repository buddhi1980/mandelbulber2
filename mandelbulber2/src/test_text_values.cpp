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
 * unit test for semicolons and line breaks in the values of a settings file
 */

#include "test.hpp"

#include <memory>

#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"
#include "settings.hpp"

// containers as in the program, with their names
static void InitContainers(
	std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fractPar)
{
	par->SetContainerName("main");
	InitParams(par);
	InitNodeParams(1, par);
	InitMaterialParams(1, par);
	for (int i = 0; i < fractPar->size(); i++)
	{
		fractPar->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(fractPar->at(i));
	}
}

// The semicolon ends a value in a settings file, but it is also allowed in the name of a file.
void Test::settingsTextValues() const
{
	const QStringList values = {"sounds/session;2.wav", ";", "two\nlines", "100%;", "encoded:x",
		"plain name.wav", "50% off.wav", "50%2 off%3.wav", "%2;%3.wav", "żółć;.wav"};
	const QStringList scripts = {"", "sin(1);cos(2)", "sin(1)"};

	// one parameter for each value
	auto init = [&](std::shared_ptr<cParameterContainer> par,
								std::shared_ptr<cFractalContainer> fractPar)
	{
		InitContainers(par, fractPar);
		for (int i = 0; i < values.size(); i++)
			par->addParam(QString("test_text_%1").arg(i), QString(), morphNone, paramStandard);
	};

	for (cSettings::enumFormat format :
		{cSettings::formatFullText, cSettings::formatCondensedText, cSettings::formatNetRender})
	{
		for (const QString &script : scripts)
		{
			std::shared_ptr<cParameterContainer> par(new cParameterContainer());
			std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
			init(par, fractPar);
			for (int i = 0; i < values.size(); i++)
			{
				par->Set(QString("test_text_%1").arg(i), values[i]);
				par->SetScript(QString("test_text_%1").arg(i), script);
			}
			par->Set("fov", 0.75);
			par->SetScript("fov", script);

			cSettings saved(format);
			saved.CreateText(par, fractPar);
			// other values are written as before
			if (script == "sin(1)")
			{
				QVERIFY(saved.GetSettingsText().contains(" plain name.wav;sin(1);\n"));
				QVERIFY(saved.GetSettingsText().contains(" 50% off.wav;sin(1);\n"));
			}

			cSettings loaded(format);
			loaded.BeQuiet(true);
			QVERIFY(loaded.LoadFromString(saved.GetSettingsText()));
			std::shared_ptr<cParameterContainer> parLoaded(new cParameterContainer());
			std::shared_ptr<cFractalContainer> fractLoaded(new cFractalContainer());
			init(parLoaded, fractLoaded);
			QVERIFY(loaded.Decode(parLoaded, fractLoaded));

			for (int i = 0; i < values.size(); i++)
			{
				const QString name = QString("test_text_%1").arg(i);
				QCOMPARE(parLoaded->Get<QString>(name), values[i]);
				QCOMPARE(parLoaded->GetScript(name), script);
			}
			QCOMPARE(parLoaded->Get<double>("fov"), 0.75);
			QCOMPARE(parLoaded->GetScript("fov"), script);
		}
	}

	// the sound file of an animated parameter is read after the animation table
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
	InitContainers(par, fractPar);
	std::shared_ptr<cKeyframes> keyframes(new cKeyframes());
	keyframes->AddAnimatedParameter("fov", par->GetAsOneParameter("fov"), par);
	keyframes->AddFrame(par, fractPar, 10);
	par->Set("animsound_soundfile_main_fov", QString("session;2.wav"));
	cSettings saved(cSettings::formatCondensedText);
	saved.CreateText(par, fractPar, nullptr, keyframes);

	cSettings loaded(cSettings::formatCondensedText);
	loaded.BeQuiet(true);
	QVERIFY(loaded.LoadFromString(saved.GetSettingsText()));
	std::shared_ptr<cParameterContainer> parLoaded(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractLoaded(new cFractalContainer());
	InitContainers(parLoaded, fractLoaded);
	std::shared_ptr<cKeyframes> keyframesLoaded(new cKeyframes());
	QVERIFY(loaded.Decode(parLoaded, fractLoaded, nullptr, keyframesLoaded));
	QCOMPARE(parLoaded->Get<QString>("animsound_soundfile_main_fov"), QString("session;2.wav"));
	QCOMPARE(parLoaded->GetScript("animsound_soundfile_main_fov"), QString());
}
