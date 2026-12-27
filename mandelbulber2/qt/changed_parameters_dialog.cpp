/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2020 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * table with all parameters which are different from their default values
 */

#include "changed_parameters_dialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QEvent>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtNumeric>

#include "src/animation_flight.hpp"
#include "src/animation_keyframes.hpp"
#include "src/camera_target.hpp"
#include "src/fractal_container.hpp"
#include "src/global_data.hpp"
#include "src/initparameters.hpp"
#include "src/interface.hpp"
#include "src/keyframes.hpp"
#include "src/parameters.hpp"
#include "src/undo.h"

#include "formula/definition/all_fractal_list.hpp"

using namespace parameterContainer;

cChangedParametersDialog::cChangedParametersDialog(QWidget *parent) : QDialog(parent)
{
	setWindowTitle(tr("Changed parameters"));
	resize(800, 600);

	lineEditFilter = new QLineEdit(this);
	lineEditFilter->setPlaceholderText(tr("Search"));
	lineEditFilter->setClearButtonEnabled(true);

	treeWidget = new QTreeWidget(this);
	treeWidget->setRootIsDecorated(false);
	treeWidget->setAlternatingRowColors(true);
	treeWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
	treeWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
	treeWidget->setContextMenuPolicy(Qt::CustomContextMenu);
	treeWidget->setHeaderLabels({tr("Group"), tr("Parameter"), tr("Value"), tr("Default value")});
	treeWidget->setSortingEnabled(true);
	treeWidget->sortByColumn(columnGroup, Qt::AscendingOrder);

	QLabel *labelInfo = new QLabel(
		tr("Double-click a value to change it. Right-click a parameter for more functions."), this);
	labelInfo->setWordWrap(true);

	QPushButton *buttonReset = new QPushButton(tr("Reset selected to default"), this);
	buttonReset->setObjectName("pushButton_reset_selected");
	buttonReset->setAutoDefault(false);
	QPushButton *buttonClose = new QPushButton(tr("Close"), this);
	buttonClose->setAutoDefault(false);

	QHBoxLayout *layoutButtons = new QHBoxLayout();
	layoutButtons->addWidget(buttonReset);
	layoutButtons->addStretch();
	layoutButtons->addWidget(buttonClose);

	QVBoxLayout *layout = new QVBoxLayout(this);
	layout->addWidget(lineEditFilter);
	layout->addWidget(treeWidget);
	layout->addWidget(labelInfo);
	layout->addLayout(layoutButtons);

	connect(lineEditFilter, &QLineEdit::textChanged, this, &cChangedParametersDialog::slotFilter);
	connect(treeWidget, &QTreeWidget::itemDoubleClicked, this,
		&cChangedParametersDialog::slotItemDoubleClicked);
	connect(treeWidget, &QTreeWidget::itemChanged, this, &cChangedParametersDialog::slotItemChanged);
	connect(treeWidget, &QTreeWidget::customContextMenuRequested, this,
		&cChangedParametersDialog::slotContextMenu);
	connect(buttonReset, &QPushButton::clicked, this, &cChangedParametersDialog::slotResetSelected);
	connect(buttonClose, &QPushButton::clicked, this, &QDialog::close);

	slotRefresh();
	for (int i = 0; i < treeWidget->columnCount(); i++)
		treeWidget->resizeColumnToContents(i);
	treeWidget->setColumnWidth(columnValue, qMin(treeWidget->columnWidth(columnValue), 300));
}

bool cChangedParametersDialog::IsEditable(const QString &parameterName)
{
	// objects, lights and materials have to be added and removed in the main window
	if (parameterName.endsWith("_is_defined")) return false;
	if (parameterName.startsWith("node_") && parameterName.endsWith("_definition")) return false;
	// the place of the object has to be converted, this is done by the checkbox of the object
	if (parameterName.startsWith("node_") && parameterName.endsWith("_lock_to_camera")) return false;
	// calculated from camera, target and camera_top
	if (parameterName == "camera_rotation" || parameterName == "camera_distance_to_target")
		return false;
	// needs the editor for custom formulas
	if (parameterName == "formula_code") return false;
	return true;
}

// the only text which can have more lines in a settings file
static bool IsMultiLineText(const QString &parameterName)
{
	return parameterName == "description";
}

void cChangedParametersDialog::AddParameters(
	const QString &group, const std::shared_ptr<cParameterContainer> &container)
{
	for (const QString &name : container->GetListOfParameters())
	{
		if (container->GetParameterType(name) != paramStandard) continue;
		// a parameter with a script is saved also with its default value
		if (container->isDefaultValue(name) && !container->HasScript(name)) continue;

		const cOneParameter parameter = container->GetAsOneParameter(name);
		const auto valueAsText = [&](enumValueSelection selection)
		{
			if (parameter.GetValueType() == typeBool)
				return parameter.Get<bool>(selection) ? QString("true") : QString("false");
			return parameter.Get<QString>(selection);
		};

		QTreeWidgetItem *item = new QTreeWidgetItem(treeWidget);
		item->setText(columnGroup, group);
		item->setData(columnGroup, Qt::UserRole, container->GetContainerName());
		item->setText(columnName, name);
		item->setText(columnValue, valueAsText(valueActual));
		item->setData(columnValue, Qt::UserRole, item->text(columnValue));
		item->setText(columnDefault, valueAsText(valueDefault));
		item->setToolTip(columnValue, parameter.GetScript());
		if (IsEditable(name))
			item->setFlags(item->flags() | Qt::ItemIsEditable);
		else
			item->setForeground(columnValue, palette().brush(QPalette::Disabled, QPalette::Text));
	}
}

void cChangedParametersDialog::slotRefresh()
{
	if (updating) return;
	updating = true;

	gMainInterface->SynchronizeInterface(gPar, gParFractal, qInterface::read);

	// keep the selection
	QStringList selected;
	for (const QTreeWidgetItem *item : treeWidget->selectedItems())
		selected << item->data(columnGroup, Qt::UserRole).toString() + "_" + item->text(columnName);
	const int scrollPosition = treeWidget->verticalScrollBar()->value();

	treeWidget->setSortingEnabled(false);
	treeWidget->clear();
	AddParameters(tr("Main"), gPar);
	for (int i = 0; i < gParFractal->size(); i++)
		AddParameters(tr("Formula #%1").arg(i + 1), gParFractal->at(i));
	treeWidget->setSortingEnabled(true);

	for (int i = 0; i < treeWidget->topLevelItemCount(); i++)
	{
		QTreeWidgetItem *item = treeWidget->topLevelItem(i);
		item->setSelected(selected.contains(
			item->data(columnGroup, Qt::UserRole).toString() + "_" + item->text(columnName)));
	}
	slotFilter();
	treeWidget->verticalScrollBar()->setValue(scrollPosition);

	updating = false;
}

void cChangedParametersDialog::slotFilter()
{
	const QString filter = lineEditFilter->text().trimmed();
	for (int i = 0; i < treeWidget->topLevelItemCount(); i++)
	{
		QTreeWidgetItem *item = treeWidget->topLevelItem(i);
		item->setHidden(!item->text(columnName).contains(filter, Qt::CaseInsensitive)
										&& !item->text(columnGroup).contains(filter, Qt::CaseInsensitive));
	}
}

void cChangedParametersDialog::changeEvent(QEvent *event)
{
	// the settings can be changed in the main window, while this one is open
	if (event->type() == QEvent::ActivationChange && isActiveWindow()) slotRefresh();
	QDialog::changeEvent(event);
}

std::shared_ptr<cParameterContainer> cChangedParametersDialog::ContainerOfItem(
	const QTreeWidgetItem *item) const
{
	const QString containerName = item->data(columnGroup, Qt::UserRole).toString();
	for (int i = 0; i < gParFractal->size(); i++)
	{
		if (gParFractal->at(i)->GetContainerName() == containerName) return gParFractal->at(i);
	}
	return gPar;
}

void cChangedParametersDialog::EndChange()
{
	// rotation and distance are only displayed, but they have to fit to the camera
	const cCameraTarget cameraTarget(gPar->Get<CVector3>("camera"), gPar->Get<CVector3>("target"),
		gPar->Get<CVector3>("camera_top"));
	gPar->Set("camera_rotation", cameraTarget.GetRotation() * (180.0 / M_PI));
	gPar->Set("camera_distance_to_target", cameraTarget.GetDistance());

	gMainInterface->SynchronizeInterface(gPar, gParFractal, qInterface::write);
	gUndo->Store(gPar, gParFractal, gAnimFrames, gKeyframes);
	slotRefresh();
}

void cChangedParametersDialog::slotItemDoubleClicked(QTreeWidgetItem *item, int column)
{
	Q_UNUSED(column);
	if (item->flags() & Qt::ItemIsEditable) EditValue(item);
}

void cChangedParametersDialog::EditValue(QTreeWidgetItem *item)
{
	const QString name = item->text(columnName);
	if (!IsMultiLineText(name))
	{
		treeWidget->editItem(item, columnValue);
		return;
	}

	// the editor of a cell would remove the line breaks
	const std::shared_ptr<cParameterContainer> container = ContainerOfItem(item);
	bool ok = false;
	const QString text = QInputDialog::getMultiLineText(
		this, tr("Change value"), name, container->Get<QString>(name), &ok);
	if (ok) SetValue(container, name, text);
}

// Text which doesn't fit to the type of the parameter would be stored as zero or as another value.
// Returns a description of the expected value, or an empty text when the value is valid.
QString cChangedParametersDialog::ExpectedValue(
	const std::shared_ptr<cParameterContainer> &container, const QString &name, const QString &value)
{
	const QStringList parts = value.split(' ');
	const auto areNumbers = [&parts](int count)
	{
		// "1,234" copied from a system with a decimal comma would be read as 1234
		QLocale locale;
		locale.setNumberOptions(QLocale::OmitGroupSeparator | QLocale::RejectGroupSeparator);
		if (parts.size() != count) return false;
		for (const QString &part : parts)
		{
			bool valid = false;
			const double number = locale.toDouble(part, &valid);
			// not std::isfinite(): with -ffast-math the compiler may assume that it is always true
			if (!valid || !qIsFinite(number)) return false;
		}
		return true;
	};

	switch (container->GetVarType(name))
	{
		case typeBool:
			if (QStringList({"true", "false", "1", "0"}).contains(value.toLower())) return QString();
			return tr("true or false");

		case typeInt:
		{
			bool valid = false;
			const int number = value.toInt(&valid);
			if (!valid) return tr("a whole number");
			if (name == "formula")
			{
				// the other formulas would be replaced by "none"
				for (const cAbstractFractal *formula : newFractalList)
				{
					if (int(formula->getInternalId()) == number) return QString();
				}
				return tr("the number of a formula which is available in this version");
			}
			return QString();
		}

		case typeDouble: return areNumbers(1) ? QString() : tr("a number without thousands separators");

		case typeVector3:
		case typeVector4:
		{
			const int count = container->GetVarType(name) == typeVector3 ? 3 : 4;
			if (areNumbers(count)) return QString();
			return tr("%1 numbers without thousands separators, separated by spaces").arg(count);
		}

		case typeRgb:
		{
			bool valid = parts.size() == 3;
			for (const QString &part : parts)
			{
				bool isNumber = false;
				const int number = part.toInt(&isNumber, 16);
				if (!isNumber || number < 0 || number > 0xffff) valid = false;
			}
			return valid ? QString() : tr("3 hexadecimal numbers from 0 to ffff, separated by spaces");
		}

		default:
			// a line break would end the value in the settings file
			return value.contains('\n') && !IsMultiLineText(name) ? tr("a text in one line") : QString();
	}
}

void cChangedParametersDialog::SetValue(
	const std::shared_ptr<cParameterContainer> &container, const QString &name, QString value)
{
	const enumVarType type = container->GetVarType(name);
	if (type != typeString) value = value.simplified();

	const QString expected = ExpectedValue(container, name, value);
	if (!expected.isEmpty())
	{
		QMessageBox::warning(this, tr("Changed parameters"),
			tr("The value of %1 was not changed.\n\"%2\" is not valid, expected: %3.")
				.arg(name, value.left(100), expected));
		return;
	}

	if (type == typeBool) value = (value.toLower() == "true" || value == "1") ? "1" : "0";

	// the names of the frames are added to the text of the folder
	if ((name == "anim_flight_dir" || name == "anim_keyframe_dir") && !value.isEmpty()
			&& !value.endsWith('/') && !value.endsWith(QDir::separator()))
		value += QDir::separator();

	gMainInterface->SynchronizeInterface(gPar, gParFractal, qInterface::read);
	container->Set(name, value);
	EndChange();
}

void cChangedParametersDialog::slotItemChanged(QTreeWidgetItem *item, int column)
{
	if (updating || column != columnValue) return;

	const QString value = item->text(columnValue);
	const QString oldValue = item->data(columnValue, Qt::UserRole).toString();
	if (value == oldValue) return;

	updating = true;
	item->setText(columnValue, oldValue);
	updating = false;

	// the table can't be filled again while the cell is still edited
	const std::shared_ptr<cParameterContainer> container = ContainerOfItem(item);
	const QString name = item->text(columnName);
	QMetaObject::invokeMethod(
		this, [this, container, name, value]() { SetValue(container, name, value); },
		Qt::QueuedConnection);
}

void cChangedParametersDialog::slotResetSelected()
{
	QList<QTreeWidgetItem *> items;
	for (QTreeWidgetItem *item : treeWidget->selectedItems())
	{
		if (!item->isHidden() && (item->flags() & Qt::ItemIsEditable)) items << item;
	}
	if (items.isEmpty()) return;

	gMainInterface->SynchronizeInterface(gPar, gParFractal, qInterface::read);
	for (const QTreeWidgetItem *item : items)
	{
		const std::shared_ptr<cParameterContainer> container = ContainerOfItem(item);
		cOneParameter parameter = container->GetAsOneParameter(item->text(columnName));
		parameter.SetMultiVal(parameter.GetMultiVal(valueDefault), valueActual);
		// a script would change the value again
		parameter.SetScript(QString());
		container->SetFromOneParameter(item->text(columnName), parameter);
	}
	EndChange();
}

void cChangedParametersDialog::StoreAnimation()
{
	gMainInterface->SynchronizeInterface(gPar, gParFractal, qInterface::read);
	if (gUndo->IsLastState(gPar, gParFractal, gAnimFrames, gKeyframes)) return;
	gUndo->Store(gPar, gParFractal, gAnimFrames, gKeyframes);
	gUndo->FinishStore();
}

void cChangedParametersDialog::slotContextMenu(const QPoint &position)
{
	QTreeWidgetItem *item = treeWidget->itemAt(position);
	if (!item) return;
	const bool editable = item->flags() & Qt::ItemIsEditable;
	const std::shared_ptr<cParameterContainer> container = ContainerOfItem(item);
	const QString name = item->text(columnName);
	const QString containerName = container->GetContainerName();

	QMenu menu(this);
	QAction *actionEdit = menu.addAction(tr("Change value"));
	actionEdit->setEnabled(editable);
	QAction *actionReset = menu.addAction(tr("Reset selected to default"));
	actionReset->setEnabled(editable || treeWidget->selectedItems().size() > 1);
	menu.addSeparator();
	QAction *actionCopyValue = menu.addAction(tr("Copy value"));
	const QString clipboardText = QApplication::clipboard()->text();
	QAction *actionPasteValue = menu.addAction(tr("Paste value"));
	actionPasteValue->setEnabled(editable && !clipboardText.isEmpty());
	QAction *actionCopyName = menu.addAction(tr("Copy parameter name"));
	menu.addSeparator();
	QAction *actionKeyframe = menu.addAction(tr("Add to keyframe animation"));
	// the values of one frame are in one line of the settings file
	const bool canBeAnimated = editable && !IsMultiLineText(name);
	actionKeyframe->setEnabled(canBeAnimated && gKeyframes->IndexOnList(name, containerName) == -1);
	QAction *actionFlight = menu.addAction(tr("Add to flight animation"));
	actionFlight->setEnabled(canBeAnimated && gAnimFrames->IndexOnList(name, containerName) == -1);

	const QAction *selectedAction = menu.exec(treeWidget->viewport()->mapToGlobal(position));
	if (!selectedAction) return;

	if (selectedAction == actionEdit)
		EditValue(item);
	else if (selectedAction == actionReset)
		slotResetSelected();
	else if (selectedAction == actionCopyValue)
		QApplication::clipboard()->setText(item->text(columnValue));
	else if (selectedAction == actionPasteValue)
	{
		// a copied line can have a line break at its end
		QString value = clipboardText;
		if (!IsMultiLineText(name) && value.endsWith('\n')) value.chop(1);
		SetValue(container, name, value);
	}
	else if (selectedAction == actionCopyName)
		QApplication::clipboard()->setText(name);
	else if (selectedAction == actionKeyframe)
	{
		StoreAnimation();
		gKeyframeAnimation->AddAnimatedParameter(name, container);
		gKeyframeAnimation->RefreshTable();
		StoreAnimation();
	}
	else if (selectedAction == actionFlight)
	{
		StoreAnimation();
		gAnimFrames->AddAnimatedParameter(name, container->GetAsOneParameter(name));
		gFlightAnimation->RefreshTable();
		StoreAnimation();
	}
}
