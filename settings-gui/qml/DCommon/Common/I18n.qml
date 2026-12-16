pragma Singleton

import QtQuick

QtObject {
    id: root

    property var backend: null

    readonly property bool isRtl: backend && backend.isRtl !== undefined ? backend.isRtl : false

    readonly property int revision: backend && backend.revision !== undefined ? backend.revision + 1 : 0

    function tr(term, context, isRealContext) {
        const revision = root.revision;
        return backend && typeof backend.tr === "function" ? backend.tr(term, revision) : term;
    }
}
