import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ColumnLayout {
    id: view
    property var result: ({})
    property bool stale: false
    signal calculateRequested()
    RowLayout {
        Button {
            id: stabilityButtonItem; objectName: "stabilityButton"; text: "计算 GZ 曲线"
            onClicked: view.calculateRequested()
            contentItem: Text {
                text: stabilityButtonItem.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                implicitWidth: 126; implicitHeight: 30; radius: 6
                color: stabilityButtonItem.down ? "#004E92" : stabilityButtonItem.hovered ? "#0A84FF" : "#0067C0"
                border.color: "#2563EB"; border.width: 1
            }
        }
        CheckBox { id: tableMode; text: "显示数值表" }
        Label { text: "0°—90° / 每 5°"; color: "#4B5563" }
    }
    Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#374151"; text: "固定零纵倾、固定重心；未计入液舱重分布。红线表示甲板边缘浸水，灰线表示已检出开口进水后的密闭船体诊断值，不代表实际进水后稳性。" }
    Label {
        objectName: "floodingStatus"
        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#B45309"
        text: view.stale || !view.result.points ? "" : !view.result.openings_assessed ? "未配置开口：进水角未评估。请在设备与装甲页添加不可关闭开口的下缘位置。" : (view.result.downflooding_angle_deg === null || view.result.downflooding_angle_deg === undefined) ? "0°—90° 采样未检出开口浸水；采样间隔 5°。" : "开口进水角约 "+Number(view.result.downflooding_angle_deg).toFixed(3)+"°；首个检出区间 "+view.result.crossing_bracket_start_deg+"°—"+view.result.crossing_bracket_end_deg+"°，区间内已细化。"
    }
    Label { text: view.stale ? "输入已修改，请重新计算。" : view.result.points ? "" : "点击计算获得当前设计的复原力臂曲线。"; color: "#4B5563" }
    Canvas {
        id: graph; objectName: "stabilityCanvas"
        visible: !tableMode.checked; Layout.fillWidth: true; Layout.fillHeight: true
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections { target: view; function onResultChanged(){graph.requestPaint()} function onStaleChanged(){graph.requestPaint()} }
        onPaint: {
            let c=getContext("2d");c.reset();c.fillStyle="#F7F9FC";c.fillRect(0,0,width,height)
            let points=view.result.points
            if(view.stale || !points || points.length<2) return
            let ymin=0,ymax=0.1
            for(let p of points){ymin=Math.min(ymin,p.gz_m);ymax=Math.max(ymax,p.gz_m)}
            let pad=(ymax-ymin)*0.1;ymin-=pad;ymax+=pad
            let left=60,top=25,w=width-90,h=height-70
            if(w<=0||h<=0)return
            function x(a){return left+w*a/90}
            function y(v){return top+h*(ymax-v)/(ymax-ymin)}
            c.font="12px sans-serif";c.lineWidth=1
            for(let i=0;i<=6;i++){
                let v=ymin+(ymax-ymin)*i/6
                c.strokeStyle="#D5DEE9";c.beginPath();c.moveTo(left,y(v));c.lineTo(left+w,y(v));c.stroke()
                c.fillStyle="#4B5563";c.fillText(v.toFixed(2),5,y(v)+4);c.fillText(String(i*15),x(i*15)-8,top+h+20)
            }
            c.fillText("GZ / m",5,15);c.fillText("横倾角 / °",width-88,height-5)
            c.strokeStyle="#4B5563";c.beginPath();c.moveTo(left,y(0));c.lineTo(left+w,y(0));c.stroke();c.lineWidth=2
            for(let i=1;i<points.length;i++) {
                let a=points[i-1],b=points[i];c.strokeStyle=b.beyond_downflooding?"#6F8399":b.deck_edge_immersed?"#DC2626":"#0A84FF"
                let cutoff=view.result.downflooding_angle_deg
                if(cutoff !== null && cutoff>a.angle_deg && cutoff<b.angle_deg) {
                    let gz=a.gz_m+(b.gz_m-a.gz_m)*(cutoff-a.angle_deg)/(b.angle_deg-a.angle_deg)
                    c.strokeStyle=a.deck_edge_immersed?"#DC2626":"#0A84FF";c.beginPath();c.moveTo(x(a.angle_deg),y(a.gz_m));c.lineTo(x(cutoff),y(gz));c.stroke()
                    c.strokeStyle="#6F8399";c.beginPath();c.moveTo(x(cutoff),y(gz));c.lineTo(x(b.angle_deg),y(b.gz_m));c.stroke();continue
                }
                c.beginPath();c.moveTo(x(a.angle_deg),y(a.gz_m));c.lineTo(x(b.angle_deg),y(b.gz_m));c.stroke()
            }
            if(view.result.downflooding_angle_deg !== null && view.result.downflooding_angle_deg !== undefined) {
                let px=x(view.result.downflooding_angle_deg);c.strokeStyle="#B45309";c.lineWidth=1;c.beginPath();c.moveTo(px,top);c.lineTo(px,top+h);c.stroke();c.fillStyle="#B45309";c.fillText("开口进水",Math.min(px+4,width-65),top+12)
            }
        }
    }
    ScrollView {
        visible: tableMode.checked; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
        ColumnLayout {
            Label { text: "横倾角 / °        GZ / m        质量残差 / kg        状态"; color: "#4B5563" }
            Repeater {
                model: view.stale ? [] : (view.result.points || [])
                Label { required property var modelData; font.family: "Consolas"; text: Number(modelData.angle_deg).toFixed(0).padStart(5)+"        "+Number(modelData.gz_m).toFixed(5).padStart(9)+"        "+Number(modelData.mass_residual_kg).toExponential(2)+"        "+(modelData.beyond_downflooding ? "开口进水后" : modelData.deck_edge_immersed ? "甲板边缘浸水" : "—"); color: modelData.beyond_downflooding ? "#6F8399" : modelData.deck_edge_immersed ? "#DC2626" : "#1F2937" }
            }
        }
    }
}
