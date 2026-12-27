/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2017-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Sebastian Jennen (jenzebas@gmail.com)
 *
 * cFormulaComboBox - Formula Combobox for the selection of the used formula
 * This is a combobox with icons and autocomplete for fast formula access
 * The item list gets populated with the populateItemsFromFractalList()
 *
 * autocomplete adopted from here:
 * http://stackoverflow.com/questions/4827207/how-do-i-filter-the-pyqt-qcombobox-items-based-on-the-text-input
 */

#include "formula_combo_box.h"

#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QStandardItemModel>
#include <QVBoxLayout>
#include <QWidget>

#include "src/common_math.h"
#include "src/initparameters.hpp"
#include "src/parameters.hpp"
#include "src/random.hpp"
#include "src/write_log.hpp"

QMap<QString, QIcon> cFormulaComboBox::iconCache;
QList<cFormulaComboBox *> cFormulaComboBox::instances;

bool cFormulaFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
	const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
	if (index.data(cFormulaComboBox::hiddenRole).toBool()) return false;
	return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);
}

cFormulaComboBox::cFormulaComboBox(QWidget *parent) : QComboBox(parent), CommonMyWidgetWrapper(this)
{
	defaultValue = 0;
	colorSeed = 0;
	instances.append(this);
	QFontMetrics fm(font());
	int pixelFontSize = fm.height();
	int iconSize = pixelFontSize * 3;
	setIconSize(QSize(iconSize, iconSize));
	setFixedHeight(iconSize);

	setFocusPolicy(Qt::StrongFocus);
	setEditable(true);

	// add a filter model to filter matching items
	pFilterModel = new cFormulaFilterModel(this);
	pFilterModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
	pFilterModel->setSourceModel(model());

	// add a completer, which uses the filter model
	completer = new QCompleter(pFilterModel, this);
	// always show all (filtered) completions
	completer->setCompletionMode(QCompleter::UnfilteredPopupCompletion);

	setCompleter(completer);

	// connect signals
	connect(qobject_cast<const QObject *>(lineEdit()), SIGNAL(textEdited(const QString &)),
		pFilterModel, SLOT(setFilterFixedString(const QString &)));
}

cFormulaComboBox::~cFormulaComboBox()
{
	// iconCache.clear(); !!! it's is static member and shoudl be kept to the end of the universe
	instances.removeAll(this);
}

void cFormulaComboBox::onCompleterActivated(QString text)
{
	WriteLogString("onCompleterActivated: text -> ", text, 3);
	// on selection of an item from the completer, select the corresponding item from combobox
	if (!text.isEmpty())
	{
		int index = findText(text);
		setCurrentIndex(index);
		emit currentIndexChanged(index);
	}
}

void cFormulaComboBox::setModelColumn(int column)
{
	// on model column change, update the model column of the filter and completer as well
	completer->setCompletionColumn(column);
	pFilterModel->setFilterKeyColumn(column);
	QComboBox::setModelColumn(column);
}

void cFormulaComboBox::setModel(QAbstractItemModel *model)
{
	// on model change, update the models of the filter and completer as well
	QComboBox::setModel(model);
	pFilterModel->setSourceModel(model);
	completer->setModel(pFilterModel);
}

void cFormulaComboBox::populateItemsFromFractalList(QList<cAbstractFractal *> fractals,
	QList<QPair<int, QString> /* */> insertHeader, int randomSeedForColors)
{
	fractalList = fractals;
	headerList = insertHeader;
	colorSeed = randomSeedForColors;

	clear();
	for (int f = 0; f < fractals.size(); f++)
	{
		addItem(GetIconFromCache(QString::fromStdString(fractals[f]->getIconName())),
			QString::fromStdString(fractals[f]->getNameInComboBox()), f);
	}

	// set headings and separator of formulas and transforms
	QFont fontHeading;
	fontHeading.setBold(true);

	QPalette palette = window()->palette();
	QColor globalColor = palette.window().color();
	int brightness = globalColor.value();

	int rBase = globalColor.red();
	int gBase = globalColor.green();
	int bBase = globalColor.blue();

	cRandom random;
	random.Initialize(randomSeedForColors);

	int previousComboIndex = 0;

	for (int hIndex = 0; hIndex < insertHeader.size(); hIndex++)
	{
		QPair<int, QString> header = insertHeader.at(hIndex);
		int comboIndex = -1;
		for (int fIndex = 0; fIndex < fractals.size(); fIndex++)
		{
			if (fractals.at(fIndex)->getInternalId() == header.first)
			{
				// should be fIndex, but every new header inserts two new items, which have to be added
				comboIndex = fIndex + 2 * hIndex;
			}
		}

		if (comboIndex == -1)
		{
			qCritical() << "Cannot insert combobox Header!";
		}
		else
		{
			QColor itemsColor;
			if (brightness > 20)
			{
				int r = random.Random(40) + rBase - 20;
				r = clamp(r, 0, 255);
				int g = random.Random(40) + gBase - 20;
				g = clamp(g, 0, 255);
				int b = random.Random(40) + bBase - 20;
				b = clamp(b, 0, 255);
				itemsColor = QColor(r, g, b);
			}
			else
			{
				int r = random.Random(40) + rBase;
				r = clamp(r, 0, 255);
				int g = random.Random(40) + gBase;
				g = clamp(g, 0, 255);
				int b = random.Random(40) + bBase;
				b = clamp(b, 0, 255);
				itemsColor = QColor(r, g, b);
			}

			for (int i = previousComboIndex; i < comboIndex; i++)
			{
				setItemData(i, itemsColor, Qt::BackgroundRole);
			}

			previousComboIndex = comboIndex;

			insertItem(comboIndex, header.second);
			setItemData(comboIndex, fontHeading, Qt::FontRole);
			setItemData(comboIndex, Qt::AlignCenter, Qt::TextAlignmentRole);
			qobject_cast<QStandardItemModel *>(model())->item(comboIndex)->setEnabled(false);
			insertSeparator(comboIndex);
		}
	}

	InsertFavourites();
	ApplyHiddenFormulas();
}

void cFormulaComboBox::InsertFavourites()
{
	// favourite formulas are listed once more under their own header near the top of the list
	QList<int> favouriteIndexes;
	for (const QString &name : GetFavourites())
	{
		for (int fIndex = 0; fIndex < fractalList.size(); fIndex++)
		{
			if (QString::fromStdString(fractalList.at(fIndex)->getInternalName()) == name)
			{
				favouriteIndexes.append(fIndex);
				break;
			}
		}
	}
	if (favouriteIndexes.isEmpty()) return;

	// the favourites go after "None" and "Custom OpenCL formula", which lead the list
	int position = 0;
	while (position < count() && itemData(position).isValid())
	{
		int fIndex = itemData(position).toInt();
		if (fIndex < 0 || fIndex >= fractalList.size()) break;
		auto id = fractalList.at(fIndex)->getInternalId();
		if (id != fractal::none && id != fractal::custom) break;
		position++;
	}

	QFont fontHeading;
	fontHeading.setBold(true);
	insertSeparator(position);
	int headerIndex = position + 1;
	insertItem(headerIndex, tr("*** Favourites ***"));
	setItemData(headerIndex, fontHeading, Qt::FontRole);
	setItemData(headerIndex, Qt::AlignCenter, Qt::TextAlignmentRole);
	qobject_cast<QStandardItemModel *>(model())->item(headerIndex)->setEnabled(false);

	for (int i = 0; i < favouriteIndexes.size(); i++)
	{
		int fIndex = favouriteIndexes.at(i);
		insertItem(headerIndex + 1 + i,
			GetIconFromCache(QString::fromStdString(fractalList[fIndex]->getIconName())),
			QString::fromStdString(fractalList[fIndex]->getNameInComboBox()), fIndex);
	}
}

void cFormulaComboBox::ApplyHiddenFormulas()
{
	const QStringList hiddenFormulas = GetHiddenFormulas();
	if (hiddenFormulas.isEmpty()) return;

	auto *itemModel = qobject_cast<QStandardItemModel *>(model());
	auto *listView = qobject_cast<QListView *>(view());
	for (int i = 0; i < count(); i++)
	{
		if (!itemData(i).isValid()) continue; // header or separator
		const int fIndex = itemData(i).toInt();
		if (fIndex < 0 || fIndex >= fractalList.size()) continue;
		if (fractalList.at(fIndex)->getInternalId() == fractal::none)
			continue; // needed to clear a slot
		if (!hiddenFormulas.contains(QString::fromStdString(fractalList.at(fIndex)->getInternalName())))
			continue;

		setItemData(i, true, hiddenRole);
		itemModel->item(i)->setEnabled(false); // to be skipped by the keyboard and the mouse wheel
		if (listView) listView->setRowHidden(i, true);
	}
}

void cFormulaComboBox::RefreshItems()
{
	// rebuild the list and keep the selected formula without emitting a change
	if (fractalList.isEmpty()) return;
	int fractalIndex = -1;
	if (currentIndex() >= 0 && itemData(currentIndex()).isValid())
		fractalIndex = itemData(currentIndex()).toInt();

	blockSignals(true);
	populateItemsFromFractalList(fractalList, headerList, colorSeed);
	if (fractalIndex >= 0) setCurrentIndex(findData(fractalIndex));
	blockSignals(false);
}

QStringList cFormulaComboBox::GetFavourites()
{
	if (!gPar || !gPar->IfExists("favourite_formulas")) return QStringList();
	return gPar->Get<QString>("favourite_formulas").split(',', Qt::SkipEmptyParts);
}

void cFormulaComboBox::SetFavourites(const QStringList &favourites)
{
	if (!gPar) return;
	gPar->Set("favourite_formulas", favourites.join(','));
	for (cFormulaComboBox *comboBox : instances)
		comboBox->RefreshItems();
}

QStringList cFormulaComboBox::GetHiddenFormulas()
{
	if (!gPar || !gPar->IfExists("hidden_formulas")) return QStringList();
	return gPar->Get<QString>("hidden_formulas").split(',', Qt::SkipEmptyParts);
}

void cFormulaComboBox::SetHiddenFormulas(const QStringList &hiddenFormulas)
{
	if (!gPar) return;
	gPar->Set("hidden_formulas", hiddenFormulas.join(','));
	for (cFormulaComboBox *comboBox : instances)
		comboBox->RefreshItems();
}

QStringList cFormulaComboBox::GetUnknownHiddenFormulas(
	const QStringList &hiddenFormulas, const QList<cAbstractFractal *> &fractals)
{
	QStringList unknown = hiddenFormulas;
	for (cAbstractFractal *fractal : fractals)
		unknown.removeAll(QString::fromStdString(fractal->getInternalName()));
	return unknown;
}

void cFormulaComboBox::slotChooseVisibleFormulas()
{
	QDialog dialog(this);
	dialog.setWindowTitle(tr("Formulas shown in the list"));
	dialog.resize(500, 700);

	auto *layout = new QVBoxLayout(&dialog);
	auto *label = new QLabel(
		tr("Unticked formulas are not shown in the list. Settings which use them still work."),
		&dialog);
	label->setWordWrap(true);
	auto *filter = new QLineEdit(&dialog);
	filter->setPlaceholderText(tr("Search"));
	filter->setClearButtonEnabled(true);
	auto *list = new QListWidget(&dialog);
	auto *buttons =
		new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
	QPushButton *buttonTick = buttons->addButton(tr("Tick all"), QDialogButtonBox::ActionRole);
	QPushButton *buttonUntick = buttons->addButton(tr("Untick all"), QDialogButtonBox::ActionRole);
	const QString toolTip = tr("Changes only the formulas which match the search");
	buttonTick->setToolTip(toolTip);
	buttonUntick->setToolTip(toolTip);
	layout->addWidget(label);
	layout->addWidget(filter);
	layout->addWidget(list);
	layout->addWidget(buttons);

	const QStringList hiddenFormulas = GetHiddenFormulas();
	for (cAbstractFractal *fractal : fractalList)
	{
		if (fractal->getInternalId() == fractal::none) continue; // always needed to clear a slot
		const QString name = QString::fromStdString(fractal->getInternalName());
		auto *item =
			new QListWidgetItem(GetIconFromCache(QString::fromStdString(fractal->getIconName())),
				QString::fromStdString(fractal->getNameInComboBox()), list);
		item->setData(Qt::UserRole, name);
		item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
		item->setCheckState(hiddenFormulas.contains(name) ? Qt::Unchecked : Qt::Checked);
	}

	auto setAll = [list](Qt::CheckState state)
	{
		for (int i = 0; i < list->count(); i++)
			if (!list->item(i)->isHidden()) list->item(i)->setCheckState(state);
	};
	connect(buttonTick, &QPushButton::clicked, &dialog, [setAll]() { setAll(Qt::Checked); });
	connect(buttonUntick, &QPushButton::clicked, &dialog, [setAll]() { setAll(Qt::Unchecked); });
	connect(filter, &QLineEdit::textChanged, &dialog,
		[list](const QString &text)
		{
			for (int i = 0; i < list->count(); i++)
				list->item(i)->setHidden(!list->item(i)->text().contains(text, Qt::CaseInsensitive));
		});
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

	if (dialog.exec() != QDialog::Accepted) return;

	QStringList newHiddenFormulas = GetUnknownHiddenFormulas(hiddenFormulas, fractalList);
	for (int i = 0; i < list->count(); i++)
	{
		if (list->item(i)->checkState() == Qt::Unchecked)
			newHiddenFormulas.append(list->item(i)->data(Qt::UserRole).toString());
	}
	SetHiddenFormulas(newHiddenFormulas);
}

QString cFormulaComboBox::GetCurrentInternalName() const
{
	if (currentIndex() < 0 || !itemData(currentIndex()).isValid()) return QString();
	int fIndex = itemData(currentIndex()).toInt();
	if (fIndex < 0 || fIndex >= fractalList.size()) return QString();
	if (fractalList.at(fIndex)->getInternalId() == fractal::none) return QString();
	return QString::fromStdString(fractalList.at(fIndex)->getInternalName());
}

void cFormulaComboBox::slotToggleFavourite()
{
	QString name = GetCurrentInternalName();
	if (name.isEmpty()) return;
	QStringList favourites = GetFavourites();
	if (favourites.contains(name))
		favourites.removeAll(name);
	else
		favourites.append(name);
	SetFavourites(favourites);
}

int cFormulaComboBox::GetDefault()
{
	if (parameterContainer && !gotDefault)
	{
		int val = parameterContainer->GetDefault<int>(parameterName);
		defaultValue = val;
		gotDefault = true;
		setToolTipText();
	}
	return defaultValue;
}

void cFormulaComboBox::paintEvent(QPaintEvent *event)
{
	GetDefault();
	QComboBox::paintEvent(event);
}

void cFormulaComboBox::contextMenuEvent(QContextMenuEvent *event)
{
	QMenu *menu = new QMenu;
	QString name = GetCurrentInternalName();
	if (!name.isEmpty())
	{
		QAction *actionFavourite = menu->addAction(
			GetFavourites().contains(name) ? tr("Remove from favourites") : tr("Add to favourites"));
		connect(actionFavourite, SIGNAL(triggered()), this, SLOT(slotToggleFavourite()));
	}
	QAction *actionVisible = menu->addAction(tr("Choose formulas shown in the list..."));
	connect(actionVisible, SIGNAL(triggered()), this, SLOT(slotChooseVisibleFormulas()));
	// the menu is deleted by CommonMyWidgetWrapper::contextMenuEvent()
	CommonMyWidgetWrapper::contextMenuEvent(event, menu);
}

QIcon cFormulaComboBox::GetIconFromCache(const QString &filename)
{
	if (!iconCache.contains(filename))
	{
		iconCache.insert(filename, QIcon(filename));
	}
	return iconCache[filename];
}

void cFormulaComboBox::resetToDefault()
{
	// the default is a formula id; map it to its item, because favourites shift the item indexes
	int selection = defaultValue;
	for (int i = 0; i < newFractalList.size(); i++)
	{
		if (newFractalList[i]->getInternalId() == selection)
		{
			selection = findData(i);
			break;
		}
	}
	setCurrentIndex(selection);
}

QString cFormulaComboBox::getDefaultAsString()
{
	return QString::number(defaultValue);
}

QString cFormulaComboBox::getFullParameterName()
{
	return parameterName;
}

void cFormulaComboBox::UpdateScriptAppearance(bool hasScript)
{
	// scripting-dependent appearance is not implemented for this widget (stub)
	Q_UNUSED(hasScript);
}
