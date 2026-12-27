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
 * unit test for texts in the animation table of a settings file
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

// A text parameter can be animated too. A line break or a semicolon in it must not split the row.
void Test::settingsAnimatedText() const
{
	const QStringList texts = {
		"first line\nsecond line", "a;b", "plain text", "50% done", "encoded:", "\r\n;", "żółć;\n"};

	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
	InitContainers(par, fractPar);

	std::shared_ptr<cKeyframes> keyframes(new cKeyframes());
	keyframes->AddAnimatedParameter("description", par->GetAsOneParameter("description"), par);
	keyframes->AddAnimatedParameter("fov", par->GetAsOneParameter("fov"), par);
	for (int i = 0; i < texts.size(); i++)
	{
		par->Set("description", texts[i]);
		par->Set("fov", 0.5 + i);
		keyframes->AddFrame(par, fractPar, 10);
	}
	// the text which every frame has, without the description section of the file
	par->Set("description", QString());

	for (cSettings::enumFormat format : {cSettings::formatFullText, cSettings::formatCondensedText})
	{
		cSettings saved(format);
		saved.CreateText(par, fractPar, nullptr, keyframes);

		cSettings loaded(format);
		loaded.BeQuiet(true);
		QVERIFY(loaded.LoadFromString(saved.GetSettingsText()));
		std::shared_ptr<cParameterContainer> parLoaded(new cParameterContainer());
		std::shared_ptr<cFractalContainer> fractLoaded(new cFractalContainer());
		InitContainers(parLoaded, fractLoaded);
		std::shared_ptr<cKeyframes> keyframesLoaded(new cKeyframes());
		loaded.Decode(parLoaded, fractLoaded, nullptr, keyframesLoaded);

		QCOMPARE(keyframesLoaded->GetNumberOfFrames(), int(texts.size()));
		for (int i = 0; i < texts.size(); i++)
		{
			const cAnimationFrames::sAnimationFrame frame = keyframesLoaded->GetFrame(i);
			QCOMPARE(frame.parameters.Get<QString>("main_description"), texts[i]);
			QCOMPARE(frame.parameters.Get<double>("main_fov"), 0.5 + i);
		}
	}

	// other texts are written as before
	cSettings plain(cSettings::formatCondensedText);
	plain.CreateText(par, fractPar, nullptr, keyframes);
	QVERIFY(plain.GetSettingsText().contains(";plain text;"));
	QVERIFY(plain.GetSettingsText().contains(";50% done;"));
}
