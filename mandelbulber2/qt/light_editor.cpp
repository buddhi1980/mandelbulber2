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

#include "light_editor.h"

#include <QDebug>
#include <QSet>

#include "ui_light_editor.h"

#include "my_combo_box.h"

#include "src/automated_widgets.hpp"
#include "src/light.h"

cLightEditor::cLightEditor(QWidget *parent) : QWidget(parent), ui(new Ui::cLightEditor)
{
	ui->setupUi(this);

	automatedWidgets = new cAutomatedWidgets(this);
	automatedWidgets->ConnectSignalsForSlidersInWindow(this);

	connect(ui->comboBox_type, qOverload<int>(&MyComboBox::currentIndexChanged), this,
		&cLightEditor::slotChangedLightType);
	connect(ui->spinboxd3_rotation_x, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
		&cLightEditor::slotChangedLightAngleX);
	connect(ui->spinboxd3_rotation_y, qOverload<double>(&QDoubleSpinBox::valueChanged), this,
		&cLightEditor::slotChangedLightAngleY);
	connect(ui->colorButton_color, &MyColorButton::valueChanged, this,
		&cLightEditor::slotChangedLightColor);
	connect(ui->widget_angle_preview, &cLightWidget::angleChanged, this,
		&cLightEditor::slotChangedLightAngles);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
	// checkStateChanged(Qt::CheckState) replaces the deprecated stateChanged(int) since Qt 6.7
	auto checkboxStateChangedSignal = &QCheckBox::checkStateChanged;
#else
	auto checkboxStateChangedSignal = &QCheckBox::stateChanged;
#endif
	connect(ui->checkBox_relative_position, checkboxStateChangedSignal, this,
		&cLightEditor::slotChangedRelativeMode);
	connect(ui->checkBox_use_target_point, checkboxStateChangedSignal, this,
		&cLightEditor::slotChangedUseTarget);

	slotChangedUseTarget(false);
}

cLightEditor::~cLightEditor()
{
	delete ui;
}

void cLightEditor::AssignLight(std::shared_ptr<cParameterContainer> params, int index)
{
	if (isLightAssigned)
	{
		qCritical() << "Material is already assigned!";
	}
	else
	{
		lightIndex = index;
		parameterContainer = params;
		isLightAssigned = true;

		QList<QWidget *> lightWidgets = findChildren<QWidget *>();
		for (auto &lightWidget : lightWidgets)
		{
			if (!lightWidget->objectName().isEmpty())
			{
				QString objectName = lightWidget->objectName();
				int posOfDash = objectName.indexOf('_');
				if (posOfDash > 0)
				{
					QString newName = objectName.insert(posOfDash, QString("_light%1").arg(index));
					lightWidget->setObjectName(newName);
				}
			}
		}
	}
}

void cLightEditor::SetPlacementMode(bool placedFromTree)
{
	this->placementFromTree = placedFromTree;
	if (!placedFromTree)
	{
		// Standalone mode (legacy docks): all placement controls stay as designed by .ui.
		// Re-run the type-dependent visibility so previously hidden widgets come back.
		slotChangedLightType(ui->comboBox_type->currentIndex());
		return;
	}

	// Tree mode: by default the node transform of the general object parameters panel
	// owns the world placement, so the light-local position inputs are hidden while the
	// node is the placement source. Both legacy checkboxes stay visible:
	// - "relative to camera" ignores the tree and turns lightN_position back into a
	//   camera-frame offset (the inputs are shown again);
	// - "use target point" aims the light at lightN_target, an absolute world-space
	//   point independent from the tree (the target inputs stay visible when set).
	// Rotation spin boxes and the angle dial remain visible: lightN_rotation is applied
	// as a node-local aim offset on top of the node rotation.
	applyPlacementHiding();

	// The dial must follow the camera-relative switch (its state is bound to
	// lightN_relative_position by the interface synchronizer).
	ui->widget_angle_preview->SetRelativeMode(ui->checkBox_relative_position->isChecked());
}

void cLightEditor::applyPlacementHiding()
{
	if (!placementFromTree) return;

	// Widget names carry the "_lightN" tag inserted by AssignLight(); strip it so the
	// comparison works regardless of the light index.
	const QString lightTag = QString("_light%1").arg(lightIndex);
	// lightN_position edits a camera-frame offset only while the relative-position
	// checkbox is on; otherwise the objects-tree node owns the placement.
	const bool showPosition = ui->checkBox_relative_position->isChecked();
	// Position row widgets of groupBox_3 (label/label_21/22/23 are the "Position:",
	// "x:", "y:", "z:" texts; the target row has its own label_target* names).
	static const QSet<QString> positionWidgets = {"vect3_position_x", "vect3_position_y",
		"vect3_position_z", "label", "label_21", "label_22", "label_23"};

	for (QWidget *widget : findChildren<QWidget *>())
	{
		QString baseName = widget->objectName();
		baseName.remove(lightTag);
		if (positionWidgets.contains(baseName)) widget->setVisible(showPosition);
	}
}

void cLightEditor::slotChangedLightType(int index)
{
	cLight::enumLightType lightType = static_cast<cLight::enumLightType>(index);

	bool useTarget = ui->checkBox_use_target_point->isChecked();

	ui->groupBox_cone_options->setEnabled(lightType == cLight::lightConical);
	ui->groupBox_projection_options->setEnabled(lightType == cLight::lightProjection);
	ui->widget_angle_preview->setEnabled(lightType == cLight::lightDirectional);

	bool visibleTarget = useTarget || (lightType == cLight::lightBeam);
	bool visibleAngle = !useTarget && (lightType != cLight::lightBeam);

	ui->checkBox_use_target_point->setVisible(lightType != cLight::lightBeam);

	ui->label_angle->setVisible(visibleAngle);
	ui->label_horizontal->setVisible(visibleAngle);
	ui->label_vertical->setVisible(visibleAngle);
	ui->label_roll->setVisible(visibleAngle);

	ui->spinboxd3_rotation_x->setVisible(visibleAngle);
	ui->spinboxd3_rotation_y->setVisible(visibleAngle);
	ui->spinboxd3_rotation_z->setVisible(visibleAngle);

	ui->label_target->setVisible(visibleTarget);
	ui->label_target_x->setVisible(visibleTarget);
	ui->label_target_y->setVisible(visibleTarget);
	ui->label_target_z->setVisible(visibleTarget);

	ui->vect3_target_x->setVisible(visibleTarget);
	ui->vect3_target_y->setVisible(visibleTarget);
	ui->vect3_target_z->setVisible(visibleTarget);

	// In tree placement mode the light-local position controls must keep their
	// relative-checkbox-dependent visibility even after a type change re-computed the
	// other widgets (the target row stays available: it edits an absolute world point).
	applyPlacementHiding();
}

void cLightEditor::slotChangedLightAngleX(double angle)
{
	double newLightAngle = angle / 180.0 * M_PI;
	if (newLightAngle != lightAngleAlpha)
	{
		lightAngleAlpha = newLightAngle;
		CVector3 lightAngle(-lightAngleAlpha, lightAngleBeta, 0.0);
		ui->widget_angle_preview->SetLightAngle(lightAngle);
	}
}

void cLightEditor::slotChangedLightAngleY(double angle)
{
	double newLightAngle = angle / 180.0 * M_PI;
	if (newLightAngle != lightAngleBeta)
	{
		lightAngleBeta = newLightAngle;
		CVector3 lightAngle(-lightAngleAlpha, lightAngleBeta, 0.0);
		ui->widget_angle_preview->SetLightAngle(lightAngle);
	}
}

void cLightEditor::slotChangedLightColor()
{
	sRGB color = ui->colorButton_color->GetColor();
	sRGBFloat fColor(color.R / 65535.0, color.G / 65535.0, color.B / 65535.0);
	ui->widget_angle_preview->SetLightColor(fColor);
}

void cLightEditor::slotChangedLightAngles(double alpha, double beta)
{
	ui->spinboxd3_rotation_x->setValue(-alpha * 180.0 / M_PI);
	ui->spinboxd3_rotation_y->setValue(-beta * 180.0 / M_PI);
}

void cLightEditor::slotChangedRelativeMode(int state)
{
	ui->widget_angle_preview->SetRelativeMode(bool(state));
	// In tree mode the light-local position inputs are meaningful only for
	// camera-relative lights (otherwise the node transform owns the placement).
	applyPlacementHiding();
}

void cLightEditor::slotChangedUseTarget(int state)
{
	ui->label_angle->setVisible(!state);
	ui->label_horizontal->setVisible(!state);
	ui->label_vertical->setVisible(!state);
	ui->label_roll->setVisible(!state);

	ui->spinboxd3_rotation_x->setVisible(!state);
	ui->spinboxd3_rotation_y->setVisible(!state);
	ui->spinboxd3_rotation_z->setVisible(!state);

	ui->label_target->setVisible(state);
	ui->label_target_x->setVisible(state);
	ui->label_target_y->setVisible(state);
	ui->label_target_z->setVisible(state);

	ui->vect3_target_x->setVisible(state);
	ui->vect3_target_y->setVisible(state);
	ui->vect3_target_z->setVisible(state);

	// Re-apply tree-mode hiding so toggling target usage does not reveal position controls.
	applyPlacementHiding();
}
