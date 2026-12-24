/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2020-22 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * TODO: description
 */

#ifndef MANDELBULBER2_QT_LIGHT_EDITOR_H_
#define MANDELBULBER2_QT_LIGHT_EDITOR_H_

#include <memory>

#include <QWidget>

class cAutomatedWidgets;
class cParameterContainer;

namespace Ui
{
class cLightEditor;
}

class cLightEditor : public QWidget
{
	Q_OBJECT

public:
	explicit cLightEditor(QWidget *parent = nullptr);
	~cLightEditor() override;
	void AssignLight(std::shared_ptr<cParameterContainer> params, int index);

	// When a light is edited as an objects-tree node, its default placement comes from
	// the node transform in the general object parameters panel, so the light-local
	// position inputs are hidden. Both legacy checkboxes stay visible: the
	// camera-relative switch (lightN_relative_position) ignores the tree relations and
	// shows the position inputs again as camera-frame offsets, and "use target point"
	// (lightN_use_target_point) aims the light at lightN_target given as an absolute
	// world-space position. The rotation spin boxes and the angle dial stay active:
	// lightN_rotation composes with the node rotation as a local aim offset (baked by
	// cLight::ApplyNodeTransform).
	void SetPlacementMode(bool placedFromTree);

private:
	Ui::cLightEditor *ui;
	int lightIndex = -1;

	bool isLightAssigned = false;
	bool placementFromTree = false;
	double lightAngleAlpha = 0.0;
	double lightAngleBeta = 0.0;

	// Toggles the light-local position inputs in tree mode: hidden while the node
	// transform owns the placement, shown again for camera-relative lights. No-op when
	// the editor is in standalone mode.
	void applyPlacementHiding();

	std::shared_ptr<cParameterContainer> parameterContainer;
	cAutomatedWidgets *automatedWidgets;

private slots:
	void slotChangedLightType(int index);
	void slotChangedLightAngleX(double angle);
	void slotChangedLightAngleY(double angle);
	void slotChangedLightColor();
	void slotChangedLightAngles(double alpha, double beta);
	void slotChangedRelativeMode(int state);
	void slotChangedUseTarget(int state);
};

#endif /* MANDELBULBER2_QT_LIGHT_EDITOR_H_ */
