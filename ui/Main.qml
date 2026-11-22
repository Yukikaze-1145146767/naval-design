import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

ApplicationWindow {
    id: window
    width: 1360; height: 900
    minimumWidth: 1000; minimumHeight: 700
    visible: true
    title: "Naval Design · 1890—1950 · 0.4 beta"
    color: "#EEF2F7"
    palette.window: "#EEF2F7"
    palette.base: "#FFFFFF"
    palette.text: "#1F2937"
    palette.windowText: "#1F2937"
    palette.button: "#F1F4F8"
    palette.buttonText: "#1F2937"
    palette.highlight: "#0067C0"
    palette.highlightedText: "#FFFFFF"
    palette.mid: "#D5DEE9"
    palette.midlight: "#D5DEE9"
    palette.dark: "#DCE3EC"
    palette.light: "#C9D4E2"
    property bool dirty: false
    property bool stale: false
    property var report: backend.result
    property string pendingAction: ""
    property bool weightsPending: false
    property bool syncingWeights: false
    property var design: ({})
    property var formErrors: ({})
    property var formDrafts: ({})

    component NavField: TextField {
        id: navField
        color: "#1F2937"; font.pixelSize: 11; padding: 5; implicitHeight: 26
        selectionColor: "#0868B8"; selectedTextColor: "#FFFFFF"
        background: Rectangle {
            color: "#F7F9FC"; radius: 6; border.width: 1
            border.color: navField.activeFocus ? "#0A84FF" : "#DCE3EC"
        }
    }
    component NavCombo: ComboBox {
        id: navCombo
        font.pixelSize: 11; implicitHeight: 26
        background: Rectangle { implicitHeight: 26; radius: 6; color: "#F7F9FC"; border.width: 1; border.color: "#D5DEE9" }
    }
    component CadScrollView: ScrollView {
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AlwaysOn
            contentItem: Rectangle { implicitWidth: 4; radius: 2; color: "#C9D4E2" }
            background: Rectangle { color: "transparent" }
        }
    }
    component GhostButton: Button {
        id: ghost
        leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
        contentItem: Text {
            text: ghost.text; color: ghost.enabled ? "#374151" : "#9CA3AF"; font.pixelSize: 11
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            implicitHeight: 30; radius: 6
            color: ghost.down ? "#E8F0FA" : ghost.hovered ? "#E8F0FA" : "#F1F4F8"
            border.width: 1; border.color: ghost.hovered ? "#9CA3AF" : "#DCE3EC"
        }
    }
    component PrimaryButton: Button {
        id: primary
        leftPadding: 14; rightPadding: 14; topPadding: 6; bottomPadding: 6
        contentItem: Text {
            text: primary.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            implicitHeight: 30; radius: 6
            color: primary.down ? "#004E92" : primary.hovered ? "#0A84FF" : "#0067C0"
            border.color: "#2563EB"; border.width: 1
        }
    }
    component KpiCard: Rectangle {
        id: kpi
        property string label: ""
        property string value: "—"
        property string unit: ""
        property color accent: "#0067C0"
        implicitHeight: 66; radius: 8; color: "#FFFFFF"; border.width: 1; border.color: "#DCE3EC"
        ColumnLayout {
            anchors.fill: parent; spacing: 0
            Rectangle { Layout.fillWidth: true; implicitHeight: 2; color: kpi.accent; opacity: 0.85 }
            ColumnLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 10; spacing: 1
                Label { text: kpi.label; color: "#6B7280"; font.pixelSize: 10 }
                RowLayout {
                    spacing: 4
                    Label { text: kpi.value; color: "#0F172A"; font.pixelSize: 20; font.family: "Cascadia Mono"; font.bold: true }
                    Label { text: kpi.unit; color: "#6B7280"; font.pixelSize: 10; font.family: "Cascadia Mono"; Layout.alignment: Qt.AlignBottom }
                }
            }
        }
    }

    function rowKey(group, index, key) { return group+"/"+index+"/"+key }
    function fieldText(key, value) {
        return formDrafts[key] !== undefined ? formDrafts[key] : value === undefined ? "" : String(value)
    }
    function stageField(key, text) {
        let drafts=Object.assign({},formDrafts)
        drafts[key]=text;formDrafts=drafts
        dirty=true;stale=true
    }
    function flushPendingEdit() {
        // Move focus to the tab selector so a focused TextField emits editingFinished
        // before calculate/save reads editor.text.
        if (window.activeFocusItem !== tabs) tabs.forceActiveFocus()
    }
    function removeRowState(group, index) {
        // Preserve other rows' drafts/errors as their array indexes shift.
        function remap(values) {
            let next={}
            for(let key in values) {
                let parts=key.split("/")
                if(parts.length===3 && parts[0]===group) {
                    let row=Number(parts[1])
                    if(row===index) continue
                    if(row>index) key=rowKey(group,row-1,parts[2])
                }
                next[key]=values[parts.join("/")]
            }
            return next
        }
        formErrors=remap(formErrors);formDrafts=remap(formDrafts)
        localError.text=Object.values(formErrors).join("\n")
    }
    function fieldLabel(key) {
        let names={name:"名称",source_note:"参数来源",mass_kg:"重量 / kg",x_m:"纵坐标 / m",y_m:"横坐标 / m",z_m:"高度 / m",length_m:"分布长度 / m",caliber_mm:"口径 / mm",mount_count:"炮座数量",barrels_per_mount:"每座炮管数",rounds_per_barrel:"每管备弹量",mount_mass_kg:"每座完整重量 / kg",round_mass_kg:"每发完整弹药 / kg",magazine_x_m:"弹药纵坐标 / m",magazine_y_m:"弹药横坐标 / m",magazine_z_m:"弹药高度 / m",magazine_length_m:"弹药分布长度 / m",area_m2:"面积 / m²",thickness_mm:"厚度 / mm",density_kg_m3:"密度 / kg/m³",liquid_density_kg_m3:"液体密度 / kg/m³",transverse_second_moment_m4:"液面二次矩 / m⁴",load_fraction:"负荷比例",kg_per_kwh:"耗油率 / kg/kWh"}
        return names[key] || key
    }
    function formError(key, message) {
        let errors=Object.assign({},formErrors)
        if(message) errors[key]=message
        else {
            delete errors[key]
            let drafts=Object.assign({},formDrafts);delete drafts[key];formDrafts=drafts
        }
        formErrors=errors
        localError.text=Object.values(errors).join("\n")
    }
    function setParameter(group, key, text, numeric) {
        let errorKey=group+"."+key
        stageField(errorKey,text)
        if (!syncWeights()) return
        try {
            let d = JSON.parse(editor.text)
            let v = numeric ? Number(text) : text
            if (numeric && (!text.trim() || !Number.isFinite(v))) throw new Error("请输入有限数字")
            if (group) d[group][key] = v; else d[key] = v
            formError(errorKey, "")
            editor.text = JSON.stringify(d, null, 2)
        } catch(e) { formError(errorKey,e.toString()) }
    }
    function resultNumber(group, key, digits) {
        return !stale && report[group] && report[group][key] !== undefined ? Number(report[group][key]).toFixed(digits) : "—"
    }
    function editRow(group, index, key, text, numeric) {
        let errorKey=rowKey(group,index,key)
        if(key!=="add" && key!=="remove") stageField(errorKey,text)
        if (!syncWeights()) return
        try {
            let d = JSON.parse(editor.text), a = group === "fuel_curve" ? ((d.propulsion || (d.propulsion = {})).fuel_curve || (d.propulsion.fuel_curve = [])) : (d[group] || (d[group] = []))
            if (key === "remove") { a.splice(index, 1);removeRowState(group,index) }
            else if (key === "add") {
                if (group === "weights") a.push({name:"新设备",mass_kg:1000,x_m:60,y_m:0,z_m:5,length_m:0})
                else if (group === "armament") {
                    let center=(d.stations[0].x_m+d.stations[d.stations.length-1].x_m)/2,depth=d.stations[0].offsets[d.stations[0].offsets.length-1].z_m
                    a.push({name:"自定义炮组",source_note:"用户设计输入，未经历史校准",mount_count:1,barrels_per_mount:1,rounds_per_barrel:100,caliber_mm:152,mount_mass_kg:10000,round_mass_kg:50,x_m:center,y_m:0,z_m:depth,length_m:0,magazine_x_m:center,magazine_y_m:0,magazine_z_m:depth/4,magazine_length_m:0})
                }
                else if (group === "armour") a.push({name:"新装甲板",area_m2:10,thickness_mm:100,density_kg_m3:7850,x_m:60,y_m:0,z_m:5})
                else if (group === "tank_free_surfaces") a.push({name:"液舱",liquid_density_kg_m3:850,transverse_second_moment_m4:1})
                else if (group === "openings") a.push({name:"不可关闭开口下缘",x_m:(d.stations[0].x_m+d.stations[d.stations.length-1].x_m)/2,y_m:0,z_m:d.stations[0].offsets[d.stations[0].offsets.length-1].z_m})
            } else {
                let v = numeric ? Number(text) : text
                if (numeric && (!text.trim() || !Number.isFinite(v))) throw new Error("请输入有限数字")
                a[index][key] = v
            }
            if(key!=="add" && key!=="remove") formError(errorKey,"")
            editor.text = JSON.stringify(d,null,2);dirty=true;stale=true
        } catch(e) { dirty=true;stale=true;formError(errorKey,e.toString()) }
    }
    function syncWeights() {
        if (!weightsPending) return true
        try {
            let d = JSON.parse(editor.text), w = JSON.parse(weightsEditor.text)
            for (let key of ["name", "year", "speed_knots", "water_density_kg_m3", "kinematic_viscosity_m2_s", "weights", "tank_free_surfaces"]) d[key] = w[key]
            weightsPending = false
            editor.text = JSON.stringify(d, null, 2)
            localError.text = ""
            return true
        } catch(e) { localError.text = e.toString(); return false }
    }
    function value(key, digits) {
        return !stale && report[key] !== undefined ? Number(report[key]).toFixed(digits) : "—"
    }
    function massTonnes() {
        return !stale && report.mass_kg !== undefined ? (Number(report.mass_kg)/1000).toFixed(0) : "—"
    }
    function resistanceKn() {
        return !stale && report.resistance && report.resistance.total_n !== undefined ? (Number(report.resistance.total_n)/1000).toFixed(0) : "—"
    }
    function doPending() {
        if (pendingAction === "open") openFile.open()
        else if (pendingAction === "generate") createHull()
        else if (pendingAction === "close") { dirty = false; window.close() }
    }
    function requestAction(action) {
        pendingAction = action
        if (dirty) discard.open(); else doPending()
    }
    function createHull() {
        if(hullKind.currentIndex===0) backend.generateShip(Number(lengthInput.text),Number(beamInput.text),Number(depthInput.text),Number(draftInput.text),Number(cbInput.text),Number(cmInput.text),Number(entranceInput.text),Number(runInput.text),Number(transomInput.text),Number(kgInput.text))
        else backend.generate(Number(lengthInput.text), Number(beamInput.text), Number(depthInput.text), Number(massInput.text), Number(kgInput.text))
        if (!backend.error) { dirty = true; stale = false }
    }
    onClosing: function(event) { if (dirty) { event.accepted = false; requestAction("close") } }
    Connections {
        target: backend
        function onProjectChanged() { window.weightsPending = false; window.formErrors={}; window.formDrafts={}; editor.text = backend.projectText; localError.text = ""; window.stale = false }
    }
    Dialog {
        id: discard; title: "放弃未保存的修改？"
        anchors.centerIn: parent; modal: true
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: window.doPending()
    }
    FileDialog {
        id: openFile; title: "打开设计项目"; nameFilters: ["Naval project (*.json)"]
        onAccepted: if (backend.load(selectedFile)) { window.dirty = false; window.stale = false }
    }
    FileDialog {
        id: saveFile; title: "保存设计项目"; fileMode: FileDialog.SaveFile
        defaultSuffix: "json"; nameFilters: ["Naval project (*.json)"]
        onAccepted: if (Object.keys(window.formErrors).length===0 && backend.save(selectedFile, editor.text)) window.dirty = false
    }
    FileDialog {
        id: reportFile; title: "导出计算报告"; fileMode: FileDialog.SaveFile
        defaultSuffix: "json"; nameFilters: ["JSON report (*.json)"]
        onAccepted: if (Object.keys(window.formErrors).length===0) backend.exportReport(selectedFile, editor.text)
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient { GradientStop { position: 0; color: "#F8FAFC" } GradientStop { position: 1; color: "#E9EEF5" } }
    }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 12; spacing: 10
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 56; radius: 8
            gradient: Gradient { GradientStop { position: 0; color: "#FFFFFF" } GradientStop { position: 1; color: "#F7F9FC" } }
            border.color: "#DCE3EC"; border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 14; anchors.rightMargin: 14; spacing: 10
                Rectangle {
                    Layout.preferredWidth: 32; Layout.preferredHeight: 32; radius: 8
                    color: "#F1F4F8"; border.color: "#D5DEE9"; border.width: 1
                    Label { anchors.centerIn: parent; text: "N"; font.pixelSize: 16; font.bold: true; color: "#0067C0" }
                }
                ColumnLayout {
                    spacing: 1
                    Label { text: "Naval Design"; font.pixelSize: 13; font.bold: true; color: "#0F172A" }
                    Label { text: "概念舰船设计工作台"; font.pixelSize: 9; color: "#6B7280" }
                }
                Item { Layout.fillWidth: true }
                Label { text: "项目"; font.pixelSize: 10; color: "#9CA3AF" }
                Label { text: "/"; font.pixelSize: 10; color: "#9CA3AF" }
                Label { text: (window.design && window.design.name) ? window.design.name : "未命名项目"; font.pixelSize: 11; color: "#374151" }
                Rectangle {
                    implicitWidth: syncText.implicitWidth + 18; implicitHeight: 22; radius: 11
                    color: window.dirty ? "#FFF8E6" : "#F1F4F8"; border.color: window.dirty ? "#F1D48A" : "#D5DEE9"; border.width: 1
                    Label {
                        id: syncText; anchors.centerIn: parent; font.pixelSize: 10
                        text: window.dirty ? "● 未保存" : "● 已同步"
                        color: window.dirty ? "#B45309" : "#6B7280"
                    }
                }
                GhostButton { text: "导出报告"; onClicked: { window.flushPendingEdit(); if (window.syncWeights()) reportFile.open() } }
            }
        }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 42; radius: 8
            color: "#FFFFFF"; border.color: "#DCE3EC"; border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 10; spacing: 4
                GhostButton { text: "新建"; onClicked: window.requestAction("generate") }
                GhostButton { text: "打开"; onClicked: window.requestAction("open") }
                GhostButton { text: "保存"; onClicked: { window.flushPendingEdit(); if (window.syncWeights()) saveFile.open() } }
                GhostButton { text: "导出"; onClicked: { window.flushPendingEdit(); if (window.syncWeights()) reportFile.open() } }
                Rectangle { implicitWidth: 1; Layout.preferredHeight: 22; color: "#DCE3EC" }
                PrimaryButton { text: "计算"; onClicked: { window.flushPendingEdit(); if (Object.keys(window.formErrors).length===0 && window.syncWeights()) window.stale = !backend.calculate(editor.text) } }
                GhostButton { text: "GZ 曲线"; onClicked: { window.flushPendingEdit(); if (Object.keys(window.formErrors).length===0 && window.syncWeights()) window.stale = !backend.calculateStability(editor.text) } }
                GhostButton { text: "纵向载荷"; onClicked: { window.flushPendingEdit(); if (Object.keys(window.formErrors).length===0 && window.syncWeights()) window.stale = !backend.calculateLoads(editor.text) } }
                Item { Layout.fillWidth: true }
                Label { text: "SI · 0.4.0-beta.1"; font.pixelSize: 10; color: "#6B7280" }
            }
        }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 30; radius: 6
            color: "#FFF8E6"; border.color: "#F1D48A"; border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; spacing: 8
                Rectangle { implicitWidth: 34; implicitHeight: 18; radius: 4; color: "#FDE68A"
                    Label { anchors.centerIn: parent; text: "BETA"; font.pixelSize: 8; font.bold: true; color: "#92400E" }
                }
                Label {
                    Layout.fillWidth: true; elide: Text.ElideRight; color: "#92400E"; font.pixelSize: 10
                    text: "研究原型 0.4 · 已求解自由纵倾；GM 与阻力为平浮参考值，横倾尚未求解。动力重量与油耗为用户假设，未作历史校准。"
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            KpiCard { Layout.fillWidth: true; Layout.preferredWidth: 190; label: "排水量"; value: massTonnes(); unit: "t" }
            KpiCard { Layout.fillWidth: true; Layout.preferredWidth: 190; label: "平浮吃水"; value: window.value("draught_m", 2); unit: "m" }
            KpiCard {
                Layout.fillWidth: true; Layout.preferredWidth: 190; label: "横向 GM"; unit: "m"
                value: window.value("gm_transverse_m", 2)
                accent: !window.stale && window.report.gm_transverse_m <= 0 ? "#DC2626" : "#0067C0"
            }
            KpiCard { Layout.fillWidth: true; Layout.preferredWidth: 190; label: "总阻力"; value: resistanceKn(); unit: "kN" }
            KpiCard { Layout.fillWidth: true; Layout.preferredWidth: 190; label: "所需轴功率"; value: window.resultNumber("powering", "required_shaft_kw", 0); unit: "kW" }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 6
            Rectangle {
                Layout.preferredWidth: 300; Layout.minimumWidth: 280; Layout.maximumWidth: 330; Layout.fillHeight: true; radius: 8
                color: "#FFFFFF"; border.color: "#DCE3EC"; border.width: 1
                CadScrollView {
                    id: leftPane; anchors.fill: parent; anchors.margins: 10; clip: true; contentWidth: availableWidth
                    ColumnLayout {
                    width: leftPane.availableWidth; spacing: 8
                Label { text: "模型"; font.pixelSize: 10; color: "#6B7280"; font.letterSpacing: 1 }
                Rectangle {
                    Layout.fillWidth: true; implicitHeight: 100; color: "#F7F9FC"
                    border.color: "#DCE3EC"; border.width: 1
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 6; spacing: 1
                        Repeater {
                            model: ["参数化概念舰船", "船体", "动力与燃料", "武备与弹药", "装甲", "液舱", "开口"]
                            RowLayout {
                                required property string modelData
                                required property int index
                                Layout.fillWidth: true; spacing: 4
                                Label { text: index===0 ? "▾" : "▸"; color: index===0 ? "#0A84FF" : "#6B7280"; font.pixelSize: 10 }
                                Label { text: modelData; color: index===0 ? "#1F2937" : "#374151"; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                            }
                        }
                    }
                }
                Label { text: "任务 / 生成初始船体"; font.pixelSize: 11; color: "#0067C0"; font.bold: true }
                NavCombo {
                    id: hullKind; Layout.fillWidth: true
                    model: ["参数化概念船体", "Wigley 验证船体"]
                }
                GridLayout {
                    columns: 2; Layout.fillWidth: true
                    Label { text: "船长 / m" }
                    NavField { id: lengthInput; text: "120"; Layout.fillWidth: true }
                    Label { text: "最大船宽 / m" }
                    NavField { id: beamInput; text: "16"; Layout.fillWidth: true }
                    Label { text: "型深 / m" }
                    NavField { id: depthInput; text: "10"; Layout.fillWidth: true }
                    Label { text: "总重量 / 公吨"; visible: hullKind.currentIndex===1 }
                    NavField { id: massInput; text: "6000"; Layout.fillWidth: true; visible: hullKind.currentIndex===1 }
                    Label { text: "设计吃水 / m"; visible: hullKind.currentIndex===0 }
                    NavField { id: draftInput; text: "6"; Layout.fillWidth: true; visible: hullKind.currentIndex===0 }
                    Label { text: "方形系数 Cb / 中剖面 Cm"; visible: hullKind.currentIndex===0 }
                    RowLayout { visible: hullKind.currentIndex===0; NavField { id: cbInput; text: "0.55"; Layout.fillWidth: true; Layout.preferredWidth: 70 } NavField { id: cmInput; text: "0.90"; Layout.fillWidth: true; Layout.preferredWidth: 70 } }
                    Label { text: "艏段 / 艉段长度比例"; visible: hullKind.currentIndex===0 }
                    RowLayout { visible: hullKind.currentIndex===0; NavField { id: entranceInput; text: "0.4"; Layout.fillWidth: true; Layout.preferredWidth: 70 } NavField { id: runInput; text: "0.4"; Layout.fillWidth: true; Layout.preferredWidth: 70 } }
                    Label { text: "艉板宽度 / 船宽"; visible: hullKind.currentIndex===0 }
                    NavField { id: transomInput; text: "0"; Layout.fillWidth: true; visible: hullKind.currentIndex===0 }
                    Label { text: "垂向重心 KG / m" }
                    NavField { id: kgInput; text: "5"; Layout.fillWidth: true }
                }
                Button {
                    id: generateButton; text: "按参数新建船体"; Layout.fillWidth: true
                    onClicked: window.requestAction("generate")
                    contentItem: Text {
                        text: generateButton.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true
                        horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        implicitHeight: 30; radius: 6
                        color: generateButton.down ? "#004E92" : generateButton.hovered ? "#0A84FF" : "#0067C0"
                        border.color: "#2563EB"; border.width: 1
                    }
                }
                CadScrollView {
                    Layout.fillWidth: true; Layout.preferredHeight: 180; clip: true
                    TextArea {
                        readOnly: true; wrapMode: TextEdit.Wrap; font.pixelSize: 12; color: "#B45309"; padding: 10
                        text: window.stale ? "输入已修改，重新计算后显示结果。" : (window.report.warnings || []).join("\n\n")
                        background: Rectangle { color: "#F7F9FC"; radius: 8; border.color: "#D5DEE9"; border.width: 1 }
                    }
                }
            }
            }
            }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true; radius: 8; clip: true
                color: "#E9EEF5"; border.color: "#DCE3EC"; border.width: 1
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 8; spacing: 4
                    Rectangle {
                        Layout.fillWidth: true; implicitHeight: 26; color: "#F1F4F8"; border.color: "#DCE3EC"; border.width: 1
                        RowLayout {
                            anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 6
                            Label { text: "3D 视图"; font.pixelSize: 11; font.bold: true; color: "#1F2937" }
                            Item { Layout.fillWidth: true }
                            Label { text: "拖动旋转 · 滚轮缩放"; color: "#6B7280"; font.pixelSize: 10 }
                        }
                    }
                    Item {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        HullView {
                            anchors.fill: parent
                            stations: window.design.stations || []
                            openings: window.design.openings || []
                            armament: window.design.armament || []
                            draught: window.stale ? -1 : (window.report.trim ? window.report.trim.mid_draught_m : (window.report.draught_m === undefined ? -1 : window.report.draught_m))
                            trimSlope: !window.stale && window.report.trim ? window.report.trim.slope : 0
                        }
                        Rectangle {
                            width: 46; height: 46; anchors.top: parent.top; anchors.right: parent.right; anchors.margins: 10
                            color: "#FFFFFF"; border.color: "#C9D4E2"; border.width: 1
                            ColumnLayout {
                                anchors.fill: parent; anchors.margins: 3; spacing: 0
                                Label { text: "上"; color: "#374151"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
                                Label { text: "前   右"; color: "#374151"; font.pixelSize: 11; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
                            }
                        }
                        RowLayout {
                            anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 10; spacing: 8
                            Label { text: "X"; color: "#DC2626"; font.pixelSize: 10; font.bold: true }
                            Label { text: "Y"; color: "#16A34A"; font.pixelSize: 10; font.bold: true }
                            Label { text: "Z"; color: "#2563EB"; font.pixelSize: 10; font.bold: true }
                        }
                    }
                }
            }
            Rectangle {
                Layout.preferredWidth: 500; Layout.minimumWidth: 460; Layout.maximumWidth: 540; Layout.fillHeight: true; radius: 8; clip: true
                color: "#FFFFFF"; border.color: "#DCE3EC"; border.width: 1
                ColumnLayout {
                anchors.fill: parent; anchors.margins: 8
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: "属性检查器"; font.pixelSize: 12; font.bold: true; color: "#1F2937" }
                    Item { Layout.fillWidth: true }
                    Button {
                        id: calculateButtonItem; objectName: "calculateButton"; text: "重新计算"; highlighted: true
                        onClicked: {
                            window.flushPendingEdit()
                            if (Object.keys(window.formErrors).length===0 && window.syncWeights())
                                window.stale = !backend.calculate(editor.text)
                        }
                        contentItem: Text {
                            text: calculateButtonItem.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            implicitWidth: 92; implicitHeight: 30; radius: 6
                            color: calculateButtonItem.down ? "#004E92" : calculateButtonItem.hovered ? "#0A84FF" : "#0067C0"
                            border.color: "#2563EB"; border.width: 1
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; spacing: 12
                    ColumnLayout {
                        id: tabs; objectName: "editorTabs"; property int currentIndex: 3
                        Layout.preferredWidth: 156; Layout.minimumWidth: 156; Layout.maximumWidth: 156
                        Layout.fillHeight: true; spacing: 1; clip: true
                        Repeater {
                            model: ["重量 / JSON", "站线 / JSON", "计算报告", "动力工况", "武备设备", "功率曲线", "船体视图", "GZ 稳性", "纵向载荷"]
                            Rectangle {
                                required property string modelData
                                required property int index
                                Layout.fillWidth: true; implicitHeight: 30; radius: 6
                                color: tabs.currentIndex===index ? "#E3F0FC" : "transparent"
                                border.width: 0
                                Rectangle { width: 2; height: parent.height; color: tabs.currentIndex===index ? "#0A84FF" : "transparent" }
                                Label {
                                    anchors.fill: parent; anchors.leftMargin: 9; anchors.rightMargin: 4
                                    verticalAlignment: Text.AlignVCenter; text: modelData; elide: Text.ElideRight
                                    color: tabs.currentIndex===index ? "#2563EB" : "#4B5563"; font.pixelSize: 11
                                }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: tabs.currentIndex=index }
                            }
                        }
                        Item { Layout.fillHeight: true }
                    }
                    Item {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        StackLayout {
                            anchors.fill: parent
                            currentIndex: tabs.currentIndex
                    ColumnLayout {
                        Label { text: "直接编辑 weights 和 tank_free_surfaces；应用后同步至完整项目。"; color: "#4B5563"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                        CadScrollView {
                            Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                            TextArea {
                                id: weightsEditor; objectName: "weightsEditor"; font.family: "Consolas"; font.pixelSize: 13
                                wrapMode: TextEdit.NoWrap; selectByMouse: true; color: "#374151"
                                selectionColor: "#C9D4E2"; selectedTextColor: "#FFFFFF"; padding: 10
                                background: Rectangle { color: "#F7F9FC"; radius: 8; border.color: "#D5DEE9"; border.width: 1 }
                                onTextChanged: if (activeFocus && !window.syncingWeights) { window.dirty = true; window.stale = true; window.weightsPending = true }
                            }
                        }
                        Button {
                            id: applyButton; text: "应用重量与工况并计算"; Layout.fillWidth: true
                            onClicked: {
                                window.flushPendingEdit()
                                if (Object.keys(window.formErrors).length===0 && window.syncWeights()) window.stale = !backend.calculate(editor.text)
                            }
                            contentItem: Text {
                                text: applyButton.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true
                                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle {
                                implicitHeight: 38; radius: 9
                                color: applyButton.down ? "#004E92" : applyButton.hovered ? "#0A84FF" : "#0067C0"
                                border.color: "#2563EB"; border.width: 1
                            }
                        }
                        Label { id: localError; color: "#DC2626"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    }
                    CadScrollView {
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        TextArea {
                            id: editor; objectName: "projectEditor"; text: backend.projectText
                            readOnly: window.weightsPending
                            font.family: "Consolas"; font.pixelSize: 13; wrapMode: TextEdit.NoWrap; selectByMouse: true
                            color: "#374151"; selectionColor: "#C9D4E2"; selectedTextColor: "#FFFFFF"; padding: 10
                            background: Rectangle { color: "#F7F9FC"; radius: 8; border.color: "#D5DEE9"; border.width: 1 }
                            onTextChanged: {
                                window.stale = true
                                if (activeFocus) window.dirty = true
                                try {
                                    let d=JSON.parse(text), w={}
                                    window.design = d
                                    for (let key of ["name", "year", "speed_knots", "water_density_kg_m3", "kinematic_viscosity_m2_s", "weights", "tank_free_surfaces"]) w[key]=d[key]
                                    window.syncingWeights = true
                                    weightsEditor.text=JSON.stringify(w,null,2)
                                    window.syncingWeights = false
                                } catch(e) {}
                            }
                        }
                    }
                    CadScrollView {
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        TextArea {
                            readOnly: true; selectByMouse: true; font.family: "Consolas"; font.pixelSize: 12
                            color: "#374151"; padding: 10
                            background: Rectangle { color: "#F7F9FC"; radius: 8; border.color: "#D5DEE9"; border.width: 1 }
                            text: window.stale ? "请重新计算当前输入。" : JSON.stringify(window.report,null,2)
                        }
                    }
                    CadScrollView {
                        clip: true; Layout.fillWidth: true; Layout.fillHeight: true
                        ColumnLayout {
                            width: parent.width; spacing: 4
                            Repeater {
                                model: [
                                    ["", "name", "设计名称", false], ["", "year", "年代", true],
                                    ["", "speed_knots", "设计航速 / kn", true],
                                    ["propulsion", "installed_shaft_kw", "装机轴功率 / kW", true],
                                    ["propulsion", "propulsive_efficiency", "推进效率", true],
                                    ["propulsion", "transmission_efficiency", "传动效率", true],
                                    ["propulsion", "sea_margin", "功率裕量", true],
                                    ["propulsion", "machinery_kg_per_kw", "动力比重量", true],
                                    ["propulsion", "machinery_x_m", "动力纵向重心", true],
                                    ["propulsion", "machinery_z_m", "动力垂向重心", true],
                                    ["propulsion", "fuel_kg", "燃料 / kg", true],
                                    ["propulsion", "fuel_x_m", "燃料纵向重心 / m", true],
                                    ["propulsion", "fuel_z_m", "燃料垂向重心 / m", true],
                                    ["propulsion", "reserve_fraction", "燃料储备比例", true],
                                    ["propulsion", "cruise_knots", "巡航航速 / kn", true],
                                    ["propulsion", "auxiliary_kw", "辅机功率 / kW", true],
                                    ["propulsion", "auxiliary_sfc_kg_kwh", "辅机耗油率", true],
                                    ["resistance", "appendage_area_m2", "附体湿面积 / m²", true],
                                    ["resistance", "appendage_factor", "附体阻力系数 1+k₂", true],
                                    ["resistance", "stern_coefficient", "艉型系数", true],
                                    ["resistance", "roughness_m", "表面粗糙度 / m", true]
                                ]
                                RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Label { text: modelData[2]; Layout.preferredWidth: 125; elide: Text.ElideRight }
                                    NavField {
                                        objectName: "field_" + modelData[1]
                                        Layout.fillWidth: true
                                        text: { let d = window.design; let o = modelData[0] ? d[modelData[0]] : d; return window.fieldText(modelData[0]+"."+modelData[1],o ? o[modelData[1]] : undefined) }
                                        onTextEdited: window.stageField(modelData[0]+"."+modelData[1],text)
                                        onEditingFinished: window.setParameter(modelData[0], modelData[1], text, modelData[3])
                                    }
                                }
                            }
                            Label { text: "油耗曲线 fuel_curve、装甲板 armour、开关 enabled 及外推 allow_extrapolation 可在完整项目中修改。航程按当前排水量恒定计算。"; wrapMode: Text.WordWrap; Layout.fillWidth: true; color: "#4B5563" }
                        }
                    }
                    CadScrollView {
                        clip: true; Layout.fillWidth: true; Layout.fillHeight: true
                        ColumnLayout {
                            width: parent.width; spacing: 6
                            Repeater {
                                model: [
                                    {key:"weights", title:"设备重量与位置", fields:["name","mass_kg","x_m","y_m","z_m","length_m"]},
                                    {key:"armament", title:"武备与弹药", fields:["name","source_note","mount_count","barrels_per_mount","caliber_mm","mount_mass_kg","rounds_per_barrel","round_mass_kg","x_m","y_m","z_m","length_m","magazine_x_m","magazine_y_m","magazine_z_m","magazine_length_m"]},
                                    {key:"armour", title:"装甲板", fields:["name","area_m2","thickness_mm","density_kg_m3","x_m","y_m","z_m"]},
                                    {key:"tank_free_surfaces", title:"液舱自由液面", fields:["name","liquid_density_kg_m3","transverse_second_moment_m4"]},
                                    {key:"openings", title:"进水开口下缘", fields:["name","x_m","y_m","z_m"]},
                                    {key:"fuel_curve", title:"负荷比例与耗油率 / kg/kWh（按制动功率）", fields:["load_fraction","kg_per_kwh"]}
                                ]
                                ColumnLayout {
                                    id: section; required property var modelData
                                    Layout.fillWidth: true
                                    Label { text: section.modelData.title; font.bold: true; color: "#0067C0"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                                    Repeater {
                                        model: section.modelData.key === "fuel_curve" ? ((window.design.propulsion || {}).fuel_curve || []) : (window.design[section.modelData.key] || [])
                                        ColumnLayout {
                                            id: record; required property var modelData; required property int index
                                            Layout.fillWidth: true
                                            GridLayout {
                                                columns: 1; Layout.fillWidth: true
                                                Repeater {
                                                    model: section.modelData.fields
                                                    RowLayout {
                                                        required property string modelData
                                                        Layout.fillWidth: true
                                                        Label { text: window.fieldLabel(modelData); Layout.preferredWidth: 100; elide: Text.ElideRight }
                                                        NavField {
                                                            Layout.fillWidth: true; Layout.minimumWidth: 70
                                                            text: window.fieldText(window.rowKey(section.modelData.key,record.index,modelData),record.modelData[modelData])
                                                            objectName: section.modelData.key+"_"+record.index+"_"+modelData
                                                            onTextEdited: window.stageField(window.rowKey(section.modelData.key,record.index,modelData),text)
                                                            onEditingFinished: window.editRow(section.modelData.key,record.index,modelData,text,modelData!=="name"&&modelData!=="source_note")
                                                        }
                                                    }
                                                }
                                            }
                                            GhostButton { text: "删除此项"; objectName: "delete_"+section.modelData.key+"_"+record.index; visible: section.modelData.key !== "fuel_curve"; onClicked: window.editRow(section.modelData.key,record.index,"remove","",false) }
                                            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: "#D5DEE9" }
                                        }
                                    }
                                    GhostButton { text: "添加"; objectName: "add_"+section.modelData.key; visible: section.modelData.key !== "fuel_curve"; onClicked: window.editRow(section.modelData.key,0,"add","",false) }
                                }
                            }
                        }
                    }
                    ColumnLayout {
                        Label { text: window.stale ? "输入已修改，请重新计算。" : "航速—所需轴功率；橙色水平线为装机功率"; color: "#4B5563" }
                        Canvas {
                            id: powerPlot; Layout.fillWidth: true; Layout.fillHeight: true
                            property var data: window.report
                            property bool old: window.stale
                            onDataChanged: requestPaint()
                            onOldChanged: requestPaint()
                            onWidthChanged: requestPaint()
                            onHeightChanged: requestPaint()
                            onPaint: {
                                let c=getContext("2d");c.reset();c.fillStyle="#F7F9FC";c.fillRect(0,0,width,height)
                                let p=data.powering
                                if(old || !p || !p.curve || p.curve.length<2) return
                                let a=p.curve, xmax=a[a.length-1].speed_knots
                                let installed=(window.design.propulsion || {}).installed_shaft_kw || 0
                                let ymax=installed
                                for(let v of a) ymax=Math.max(ymax,v.shaft_kw)
                                ymax*=1.05
                                let left=68, top=24, w=width-left-24, h=height-top-48
                                if(w<=0 || h<=0 || ymax<=0) return
                                c.font="12px sans-serif";c.lineWidth=1
                                for(let i=0;i<=5;i++) {
                                    let y=top+h*(1-i/5)
                                    c.strokeStyle="#D5DEE9";c.beginPath();c.moveTo(left,y);c.lineTo(left+w,y);c.stroke()
                                    c.fillStyle="#4B5563";c.fillText((ymax*i/5).toFixed(0),4,y+4)
                                    c.fillText((xmax*i/5).toFixed(1),left+w*i/5-10,top+h+22)
                                }
                                c.fillText("kW",8,14);c.fillText("kn",width-26,height-5)
                                c.strokeStyle="#0A84FF";c.lineWidth=2;c.beginPath()
                                for(let i=0;i<a.length;i++) {let x=left+w*a[i].speed_knots/xmax,y=top+h*(1-a[i].shaft_kw/ymax);if(i===0)c.moveTo(x,y);else c.lineTo(x,y)}
                                c.stroke();c.strokeStyle="#B45309";c.beginPath();c.moveTo(left,top+h*(1-installed/ymax));c.lineTo(left+w,top+h*(1-installed/ymax));c.stroke()
                            }
                        }
                    }
                    Item {
                        Label {
                            anchors.centerIn: parent; width: parent.width - 24
                            text: "船体视图固定显示在中央预览区。选择其他检查页时，预览不会消失。"
                            color: "#6B7280"; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; font.pixelSize: 11
                        }
                    }
                    StabilityView {
                        result: window.report.stability || ({})
                        stale: window.stale
                        onCalculateRequested: {
                            window.flushPendingEdit()
                            if (Object.keys(window.formErrors).length===0 && window.syncWeights()) window.stale = !backend.calculateStability(editor.text)
                        }
                    }
                    LoadsView {
                        result: window.report.longitudinal_loads || ({})
                        stale: window.stale
                        onCalculateRequested: {
                            window.flushPendingEdit()
                            if (Object.keys(window.formErrors).length===0 && window.syncWeights()) window.stale = !backend.calculateLoads(editor.text)
                        }
                    }
                }
                    }
                }
            }
        }
        }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 26; radius: 6
            color: localError.text || backend.error ? "#FEF2F2" : "#FFFFFF"
            border.color: "#DCE3EC"; border.width: 1
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; spacing: 8
                Label {
                    Layout.fillWidth: true; elide: Text.ElideRight; font.pixelSize: 10
                    text: localError.text || backend.error || backend.status
                    color: localError.text || backend.error ? "#DC2626" : "#4B5563"
                }
                Label { text: "SI"; font.pixelSize: 10; color: "#6B7280" }
                Label { text: "0.4.0-beta.1"; font.pixelSize: 10; color: "#6B7280" }
            }
        }
    }
    Component.onCompleted: { window.stale = false }
}