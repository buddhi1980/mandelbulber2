/*
 * objects_tree.h
 *
 *  Created on: 22 lis 2025
 *      Author: krzysztof
 */

#ifndef MANDELBULBER2_QT_OBJECTS_TREE_WIDGET_H_
#define MANDELBULBER2_QT_OBJECTS_TREE_WIDGET_H_

#include <QSet>
#include <QWidget>
#include <QComboBox>
#include <QLabel>
#include <QGroupBox>
#include <QTimer>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <memory>

#include "src/algebra.hpp"
#include "src/synchronize_interface.hpp"
#include "src/object_node_type.h"
#include "my_widget_with_params.h"

// Forward declaration – full definition is only needed in the .cpp
class cMaterialWidget;

namespace Ui
{
class cObjectsTreeWidget;
}

class cObjectsTreeWidget : public QWidget, public cMyWidgetWithParams
{
	Q_OBJECT

public:
	explicit cObjectsTreeWidget(QWidget *parent = nullptr);
	~cObjectsTreeWidget() override;

	virtual void AssignParameterContainers(std::shared_ptr<cParameterContainer> _params,
		std::shared_ptr<cFractalContainer> _fractalParams) override;
	virtual void AssignSpecialWidgets(
		RenderedImage *_renderedImage, QComboBox *_mouseFunctionCombo) override;

	// Data structure for subtree node info (used by static duplicate method)
	struct sDuplicateNodeInfo
	{
		int nodeId;
		int nodeType; // enumNodeType
		int objectId;
		QString primTypeName;
		QString name;
		int parentId; // original parent node ID (before remapping)
	};

	// Parses gPar to find all nodes in the subtree rooted at 'rootNodeId'.
	// Returns nodes in pre-order (root first) so parent references are always available.
	static QList<sDuplicateNodeInfo> CollectSubtreeFromParams(
		int rootNodeId, std::shared_ptr<const cParameterContainer> params);

	// Duplicates a list of nodes in params/fractalParams.
	// nodes must be in pre-order (root first) so parent references are always available.
	// Returns the new root node ID, or -1 on failure.
	static int DuplicateNodesInParams(const QList<sDuplicateNodeInfo> &nodes,
		std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractalParams);

	// Returns the smallest light number which is not in the list, not defined in the parameters
	// and not animated.
	static int GetFreeLightNumber(
		QSet<int> usedNumbers, std::shared_ptr<cParameterContainer> params);

	void UpdateTree(
		std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractalParams);
	void StoreTreeToParams(
		std::shared_ptr<cParameterContainer> params, std::shared_ptr<cFractalContainer> fractalParams);

	static QString nodeTypeToString(enumNodeType type);

	void SynchronizeInterface(std::shared_ptr<cParameterContainer> params,
		std::shared_ptr<cFractalContainer> fractalParams, qInterface::enumReadWrite mode);

private:
	// Column indices for setText() / text() / itemWidget()
	struct treeCol
	{
		static constexpr int icon = 0;		 // QIcon
		static constexpr int name = 1;		 // display name string
		static constexpr int type = 2;		 // type string + QLabel
		static constexpr int material = 3; // miniature cMaterialWidget thumbnail
		static constexpr int enable = 4;	 // QCheckBox for node enable/disable
		static constexpr int nodeId = 5;	 // node ID as text
		static constexpr int objectId = 6; // object ID as text
	};

	// Column indices for setData() / data(col, Qt::UserRole)
	struct treeData
	{
		static constexpr int nodeId = 0;			 // int: node ID
		static constexpr int nodeType = 1;		 // int: enumNodeType
		static constexpr int objectId = 2;		 // int: object ID
		static constexpr int primTypeName = 3; // QString: e.g. "box", "sphere"
	};

	void pressedRefreshButton();

	// Rebuilds the mouse click function combo box so that it lists all objects
	// currently present in the tree (called after any tree content modification)
	void refreshMouseClickCombo();

	QList<QTreeWidgetItem *> collectAllTreeItems() const;
	QList<QPair<int, QTreeWidgetItem *>> collectSubtree(QTreeWidgetItem *root) const;
	int getNodeType(QTreeWidgetItem *item) const;
	bool isFractalInHybridGroup(QTreeWidgetItem *item) const;
	QWidget *buildTypeLabel(int currentType);
	QIcon getIconForNode(enumNodeType type, const QString &primTypeName = QString());
	void updateFractalIcon(QTreeWidgetItem *item, int objectId, int formulaEnum);
	void attachMaterialWidget(
		QTreeWidgetItem *item, int nodeId, std::shared_ptr<cParameterContainer> params);
	void attachEnableCheckbox(QTreeWidgetItem *item, int nodeId, bool checked);

	// Light nodes: shows a rectangular color swatch (the light color) in the material
	// column instead of the material miniature. Clicking the swatch opens a color dialog
	// writing lightN_color (N = node objectId).
	void attachLightColorWidget(
		QTreeWidgetItem *item, int nodeId, std::shared_ptr<cParameterContainer> params);

	// Replaces the material-column widget of an existing light node with a fresh color
	// swatch (used after the color was edited in the light editor panel).
	void refreshLightColorWidget(QTreeWidgetItem *item);

	// Resolves the icon for a light node from its current lightN_type parameter.
	static QString lightIconPathForType(int lightType);

	// Opens the modal material manager for the given tree node and writes the chosen
	// material id (or -1 for "no material") into the node_XXXX_material parameter.
	void openMaterialManagerForNode(int nodeId);

	// Finds the tree item associated with a node id (searches the whole tree).
	QTreeWidgetItem *findItemByNodeId(int nodeId) const;

	// Finds the tree item of the light node bound to the given light number (objectId).
	QTreeWidgetItem *itemForLightNumber(int lightNumber) const;
	int findNextAvailableNodeId() const;
	int findNextAvailableFractalObjectId() const;
	int findNextAvailablePrimitiveObjectId() const;
	int findNextAvailableGroupObjectId() const;

	// Next free light number: smallest positive integer that is neither a light node's
	// objectId in the current tree nor an already-defined lightN_* set in the parameters.
	// (objectId of a light node IS the light number used in the lightN_* parameter keys.)
	int findNextAvailableLightNumber() const;

	// Dialog to pick the light type (mirrors showPrimitiveSelectionDialog). Returns the
	// cLight::enumLightType value; *ok reflects whether a choice was made.
	int showLightSelectionDialog(bool *ok);
	QTreeWidgetItem *selectedGroupTarget() const;
	static bool isGroupType(enumNodeType type);
	static bool isBooleanGroupType(enumNodeType type);
	enumNodeType showGroupSelectionDialog(bool *ok);
	enumNodeType showBooleanOperatorDialog(enumNodeType currentType, bool *ok);
	QString showPrimitiveSelectionDialog(bool *ok);
	QTreeWidgetItem *createNodeItem(int nodeId, enumNodeType nodeType, int objectId,
		const QString &name, const QString &primTypeName);
	void addNodeToSelectedGroup(QTreeWidgetItem *newItem);
	void ensureNodeParamsExist(int nodeId);
	void addOrSetParam(
		std::shared_ptr<cParameterContainer> params, const QString &name, const QString &value);
	void addOrSetParam(
		std::shared_ptr<cParameterContainer> params, const QString &name, const CVector3 &value);
	void addOrSetParam(
		std::shared_ptr<cParameterContainer> params, const QString &name, double value);

	QLabel *buildInfoLabel(QTreeWidgetItem *item, enumNodeType type);
	QWidget *buildFractalEditor(int objectId, QTreeWidgetItem *item);
	QWidget *buildPrimitiveEditor(QTreeWidgetItem *item, int objectId);

	// Builds the editor panel for a light node: the light parameters editor (cLightEditor,
	// placement fields hidden, driven by the node transform) plus the general object
	// parameters (node position/rotation/scale) below it.
	QWidget *buildLightEditor(QTreeWidgetItem *item, int lightNumber);
	QWidget *buildGeneralObjectParametersEditor(QTreeWidgetItem *item);
	void hideRepeatFieldsForBooleanGroups(QWidget *widget, int nodeType);

	// Builds a compact horizontally scrollable two-row preview of the hybrid fractal
	// sequence for the given hybrid group node (row 1: iteration numbers, row 2: small
	// formula icons). Returns nullptr when no valid sequence can be resolved.
	QWidget *buildHybridSequencePreview(QTreeWidgetItem *item);

	// Returns a scaled icon of the formula used by the fractal with the given user
	// objectId, or an empty QIcon when the formula has no icon resource.
	QIcon getFractalFormulaIcon(int objectId, int iconSize);

	// Inserts 'prefix' into every immediate and nested child widget name of 'parent'
	// immediately after the first '_', so that SynchronizeInterfaceWindow can map the
	// widget to the correctly namespaced parameter (e.g. "vect3_position_x" with prefix
	// "formula_" becomes "vect3_formula_position_x").
	static void renameWidgetsWithPrefix(QWidget *parent, const QString &prefix);

	void SynchronizeEditorWidget(QWidget *widget, qInterface::enumReadWrite mode);

private slots:
	void onItemChanged(QTreeWidgetItem *item, int column);
	void slotAddGroup();
	void slotAddFractal();
	void slotAddPrimitive();
	void slotAddLight();
	void slotDeleteObject();
	void slotDuplicateObject();
	void slotItemSelectionChanged();

	// Drag-and-drop slots connected to cDragDropTreeWidget signals
	void onDragStartRequested(int nodeId, QTreeWidgetItem *item);
	void onDragMoveOverItem(QTreeWidgetItem *targetItem, int dropPosition, int sourceNodeId);
	void onDropCompleted(int nodeId, QTreeWidgetItem *targetItem, int dropPosition);
	void onTreeStructureChanged();
	void onCustomContextMenu(const QPoint &pos);
	void onFormulaChanged(int fractalIndex, int formulaEnum);
	void syncMouseClickComboForSelectedNode();

	// Toggles drawing of primitive wire-frame previews in the rendered image widget
	void slotWireframeVisibilityChanged(bool enabled);

	// Periodically checks whether object parameters changed and refreshes the preview overlay
	// (primitive wireframes and object origin crosses) while the tree dock is active
	void slotAutoRefresh();

private:
	Ui::cObjectsTreeWidget *ui;

	// Single-shot timer used to trigger preview refresh while editing object parameters
	QTimer *autoRefreshTimer = nullptr;
	QString autoRefreshLastHash;

	QTreeWidgetItem *worldItem = nullptr;

	QWidget *currentEditorWidget = nullptr;
	QVBoxLayout *editorLayout = nullptr; // layout below the tree for dynamic editors
	int lastSelectedNodeId = -1;

	// Identity of the node the currently open editor is bound to. Used to detect a stale
	// editor: after loading a different scene (File -> New, settings load) the editor may
	// still reference node_XXXX_/primitive_* parameters which the load removed, and syncing
	// it would warn on every field.
	int currentEditorNodeId = -1;
	int currentEditorNodeType = -1;
	int currentEditorObjectId = -1;

	// Destroys the open editor without pushing its values into the parameter containers.
	void discardEditorWidget();

	// True when the editor's bound node still exists in the tree with the same type and
	// object id; false for editors of nodes removed or repurposed by a scene load.
	bool editorMatchesCurrentTree() const;
	int currentFractalIndex =
		-1; // index into gParFractal for the currently edited fractal (-1 if none)

	QList<QPair<QWidget *, std::shared_ptr<cParameterContainer>>> editorSyncTargets;

	QHash<QObject *, int> checkboxToNodeId; // maps QCheckBox* -> nodeId for enable column

	bool treeSyncBlocked = false; // prevents UpdateTree during formula change

	enum DropPosition
	{
		DropOnViewport = 0,
		DropAboveItem,
		DropOnItem,
		DropBelowItem,
	};
	bool isAncestorOf(QTreeWidgetItem *potentialAncestor, QTreeWidgetItem *potentialDescendant) const;
};

#endif /* MANDELBULBER2_QT_OBJECTS_TREE_WIDGET_H_ */
