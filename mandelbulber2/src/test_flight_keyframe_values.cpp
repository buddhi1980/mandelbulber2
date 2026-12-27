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
 * Test of recording a flight while the keyframe animation is running
 */

#include "test.hpp"

#include <memory>

#include "animation_frames.hpp"
#include "flight_keyframe_values.hpp"
#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "keyframes.hpp"
#include "parameters.hpp"

// called by Test::testFlightWrapper()
void TestFlightKeyframeValues()
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer());
	std::shared_ptr<cFractalContainer> parFractal(new cFractalContainer());
	par->SetContainerName("main");
	InitParams(par);
	for (int i = 0; i < parFractal->size(); i++)
	{
		parFractal->at(i)->SetContainerName(QString("fractal") + QString::number(i));
		InitFractalParams(parFractal->at(i));
	}

	// three keyframes with 10 frames each, with a camera which has to be ignored
	std::shared_ptr<cKeyframes> keyframes(new cKeyframes());
	std::shared_ptr<cAnimationFrames> flight(new cAnimationFrames());
	const cFlightKeyframeValues values(keyframes, flight);
	QVERIFY(!values.IsAnimationAvailable());
	QVERIFY(keyframes->AddAnimatedParameter("main_camera", par, parFractal));
	QVERIFY(keyframes->AddAnimatedParameter("main_brightness", par, parFractal));
	QVERIFY(keyframes->AddAnimatedParameter("fractal0_power", par, parFractal));
	for (int k = 0; k < 3; k++)
	{
		par->Set("camera", CVector3(k, 0.0, 0.0));
		par->Set("brightness", 1.0 + k);
		parFractal->at(0)->Set("power", 8.0 - 2.0 * k);
		keyframes->AddFrame(par, parFractal, 10);
	}
	QVERIFY(values.IsAnimationAvailable());
	for (int i = 0; i < 3; i++)
		keyframes->ChangeMorphType(i, parameterContainer::morphLinear);

	flight->AddAnimatedParameter("camera", par->GetAsOneParameter("camera"), par);
	values.Prepare(par);

	// parameters which aren't in the flight are not changed
	par->Set("brightness", 7.0);
	values.SetValuesForFrame(5, par, parFractal);
	QCOMPARE(par->Get<double>("brightness"), 7.0);

	values.AddParametersToFlight(par, parFractal);
	QCOMPARE(int(flight->GetListOfUsedParameters().size()), 3);

	// the flight has its own camera and the values of the keyframe animation. The keyframe animation
	// has 21 frames, and the last one is kept after the end.
	for (int i = 0; i < 25; i++)
	{
		values.SetValuesForFrame(i, par, parFractal);
		par->Set("camera", CVector3(0.0, 0.1 * i, 0.0));
		flight->AddFrame(par, parFractal, 0);
	}
	for (int i = 0; i < 25; i++)
	{
		flight->GetFrameAndConsolidate(i, par, parFractal);
		const double position = 0.1 * qMin(i, 20);
		QCOMPARE(par->Get<CVector3>("camera").y, 0.1 * i);
		QVERIFY(fabs(par->Get<double>("brightness") - (1.0 + position)) < 1e-9);
		QVERIFY(fabs(parFractal->at(0)->Get<double>("power") - (8.0 - 2.0 * position)) < 1e-9);
	}

	// a looped keyframe animation has 30 frames and starts again
	par->Set("keyframe_animation_loop", true);
	values.Prepare(par);
	values.SetValuesForFrame(35, par, parFractal);
	QVERIFY(fabs(par->Get<double>("brightness") - 1.5) < 1e-9);
	QCOMPARE(par->Get<CVector3>("camera").y, 0.1 * 24);
}
