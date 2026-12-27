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
 * cParameterKeys - keys which increase and decrease the values of parameters
 */

#include "parameter_keys.h"

#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>

#include "my_line_edit.h"

#include "src/parameters.hpp"

cParameterKeys *cParameterKeys::instance = nullptr;

cParameterKeys::cParameterKeys(QWidget *_window, std::shared_ptr<cParameterContainer> _params)
		: QObject(_window), window(_window), params(_params)
{
	instance = this;
	mappings = FromText(params->Get<QString>("parameter_keys"));
	CreateShortcuts();
}

cParameterKeys::~cParameterKeys()
{
	if (instance == this) instance = nullptr;
}

// Keys can be any character, also those which separate the values. So all values are encoded.
QString cParameterKeys::ToText(const QList<sKeys> &list)
{
	const auto encode = [](const QString &text)
	{ return QString::fromLatin1(QUrl::toPercentEncoding(text)); };

	QStringList items;
	for (const sKeys &keys : list)
	{
		items << QStringList({encode(keys.container), encode(keys.parameter),
													 encode(keys.up.toString(QKeySequence::PortableText)),
													 encode(keys.down.toString(QKeySequence::PortableText))})
							 .join(",");
	}
	return items.join("|");
}

QList<cParameterKeys::sKeys> cParameterKeys::FromText(const QString &text)
{
	QList<sKeys> list;
	for (const QString &item : text.split("|"))
	{
		QStringList values = item.split(",");
		if (values.size() != 4) continue;
		for (QString &value : values)
			value = QUrl::fromPercentEncoding(value.toLatin1());

		const sKeys keys = {values[0], values[1], QKeySequence(values[2], QKeySequence::PortableText),
			QKeySequence(values[3], QKeySequence::PortableText)};
		if (!keys.parameter.isEmpty() && !(keys.up.isEmpty() && keys.down.isEmpty())) list << keys;
	}
	return list;
}

QWidget *cParameterKeys::FindField(const QString &container, const QString &parameter) const
{
	// searched at each use, because the fields of a formula are created again when it is changed
	for (QWidget *field : window->findChildren<QWidget *>())
	{
		if (!qobject_cast<QAbstractSpinBox *>(field) && !qobject_cast<MyLineEdit *>(field)) continue;
		if (field->objectName().startsWith("text_")) continue;

		CommonMyWidgetWrapper *wrapper = dynamic_cast<CommonMyWidgetWrapper *>(field);
		if (wrapper && wrapper->IsParameter(container, parameter)) return field;
	}
	return nullptr;
}

bool cParameterKeys::CanBeMapped(
	QWidget *field, const QString &container, const QString &parameter) const
{
	return field && FindField(container, parameter) == field;
}

cParameterKeys::sKeys cParameterKeys::GetKeys(
	const QString &container, const QString &parameter) const
{
	for (const sKeys &keys : mappings)
	{
		if (keys.container == container && keys.parameter == parameter) return keys;
	}
	return {container, parameter, QKeySequence(), QKeySequence()};
}

void cParameterKeys::SetKeys(const sKeys &keys)
{
	for (int i = mappings.size() - 1; i >= 0; i--)
	{
		if (mappings[i].container == keys.container && mappings[i].parameter == keys.parameter)
			mappings.removeAt(i);
	}
	if (!keys.up.isEmpty() || !keys.down.isEmpty()) mappings << keys;

	StoreToParameters();
	CreateShortcuts();
}

void cParameterKeys::StoreToParameters() const
{
	params->Set("parameter_keys", ToText(mappings));
}

QString cParameterKeys::UsedBy(
	const QKeySequence &key, const QString &container, const QString &parameter) const
{
	if (key.isEmpty()) return QString();

	for (const QString &name : params->GetListOfParameters())
	{
		if (name.startsWith("key_")
				&& QKeySequence(params->Get<QString>(name), QKeySequence::PortableText) == key)
			return name;
	}

	// used by the recording of a flight, see RenderedImage::keyPressEvent()
	for (const Qt::Key fixed :
		{Qt::Key_Up, Qt::Key_Down, Qt::Key_Left, Qt::Key_Right, Qt::Key_Z, Qt::Key_X, Qt::Key_Space})
	{
		if (key == QKeySequence(fixed)) return tr("Flight animation");
	}

	if (!window) return UsedByMapping(key, container, parameter);

	for (const QAction *action : window->findChildren<QAction *>())
	{
		if (action->shortcuts().contains(key)) return action->text().remove('&');
	}

	for (QShortcut *shortcut : window->findChildren<QShortcut *>())
	{
		if (!shortcuts.contains(shortcut) && shortcut->key() == key)
			return key.toString(QKeySequence::NativeText);
	}
	return UsedByMapping(key, container, parameter);
}

QString cParameterKeys::UsedByMapping(
	const QKeySequence &key, const QString &container, const QString &parameter) const
{
	for (const sKeys &keys : mappings)
	{
		if (keys.container == container && keys.parameter == parameter) continue;
		if (keys.up == key || keys.down == key) return keys.parameter;
	}
	return QString();
}

void cParameterKeys::CreateShortcuts()
{
	qDeleteAll(shortcuts);
	shortcuts.clear();
	if (!window) return;

	for (const sKeys &keys : mappings)
	{
		const auto addKey = [this, keys](const QKeySequence &key, Qt::Key arrow)
		{
			if (key.isEmpty()) return;
			// fields with the focus get letters and digits first, so typing in them still works
			QShortcut *shortcut = new QShortcut(key, window);
			shortcut->setContext(Qt::ApplicationShortcut); // also when the focus is in a floating dock
			connect(shortcut, &QShortcut::activated, this,
				[this, keys, arrow]() { Step(keys.container, keys.parameter, arrow); });
			shortcuts << shortcut;
		};
		addKey(keys.up, Qt::Key_Up);
		addKey(keys.down, Qt::Key_Down);
	}
}

// does the same as the arrow key in the field
void cParameterKeys::Step(const QString &container, const QString &parameter, Qt::Key arrow) const
{
	QWidget *field = FindField(container, parameter);
	if (!field || !field->isEnabled()) return;

	QKeyEvent press(QEvent::KeyPress, arrow, Qt::NoModifier);
	QApplication::sendEvent(field, &press);
	QKeyEvent release(QEvent::KeyRelease, arrow, Qt::NoModifier);
	QApplication::sendEvent(field, &release);

	// fields which depend on this one are updated by this signal, for example those of the camera
	QMetaObject::invokeMethod(field, "editingFinished");
}

void cParameterKeys::ShowDialog(QWidget *parent, const QString &container, const QString &parameter)
{
	QDialog dialog(parent);
	dialog.setWindowTitle(tr("Keys for %1").arg(parameter));
	QFormLayout *layout = new QFormLayout(&dialog);

	const sKeys oldKeys = GetKeys(container, parameter);
	QKeySequenceEdit *editUp = new QKeySequenceEdit(oldKeys.up, &dialog);
	QKeySequenceEdit *editDown = new QKeySequenceEdit(oldKeys.down, &dialog);
	layout->addRow(tr("Increase"), editUp);
	layout->addRow(tr("Decrease"), editDown);

	// only single keys, with or without modifiers
	for (QKeySequenceEdit *edit : {editUp, editDown})
	{
		connect(edit, &QKeySequenceEdit::editingFinished, edit,
			[edit]()
			{
				if (edit->keySequence().count() > 1)
					edit->setKeySequence(QKeySequence(edit->keySequence()[0]));
			});
	}

	QDialogButtonBox *buttons = new QDialogButtonBox(
		QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Reset, &dialog);
	layout->addRow(buttons);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	connect(buttons->button(QDialogButtonBox::Reset), &QPushButton::clicked, &dialog,
		[editUp, editDown]()
		{
			editUp->clear();
			editDown->clear();
		});
	connect(buttons, &QDialogButtonBox::accepted, &dialog,
		[&]()
		{
			const auto firstKey = [](const QKeySequenceEdit *edit)
			{
				const QKeySequence keys = edit->keySequence();
				return keys.isEmpty() ? QKeySequence() : QKeySequence(keys[0]);
			};
			const sKeys keys = {container, parameter, firstKey(editUp), firstKey(editDown)};

			QString usedBy = UsedBy(keys.up, container, parameter);
			if (usedBy.isEmpty()) usedBy = UsedBy(keys.down, container, parameter);
			if (usedBy.isEmpty() && !keys.up.isEmpty() && keys.up == keys.down) usedBy = parameter;
			if (!usedBy.isEmpty())
			{
				QMessageBox::warning(
					&dialog, dialog.windowTitle(), tr("This key is already used: %1").arg(usedBy));
				return;
			}
			SetKeys(keys);
			dialog.accept();
		});
	dialog.exec();
}
