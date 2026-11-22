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
            id: loadsButtonItem; objectName: "loadsButton"; text: "计算静水载荷"
            onClicked: view.calculateRequested()
            contentItem: Text {
                text: loadsButtonItem.text; color: "#FFFFFF"; font.pixelSize: 11; font.bold: true
                horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                implicitWidth: 132; implicitHeight: 30; radius: 6
                color: loadsButtonItem.down ? "#004E92" : loadsButtonItem.hovered ? "#0A84FF" : "#0067C0"
                border.color: "#2563EB"; border.width: 1
            }
        }
        ComboBox {
            id: quantity; font.pixelSize: 11; implicitHeight: 30
            model: ["弯矩 / MN·m", "剪力 / MN"]
            onCurrentIndexChanged: plot.requestPaint()
            background: Rectangle { implicitHeight: 30; radius: 6; color: "#F7F9FC"; border.color: "#DCE3EC"; border.width: 1 }
        }
    }
    Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#374151"; text: "自由纵倾下的等效静水梁载荷，非三维水压或应力解。分布长度为 0 的设备，以及自动动力、燃料、装甲，按集中载荷处理；船体重量应按真实纵向分布拆分。未计算波浪载荷或许用强度。" }
    Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#DC2626"; text: view.stale ? "输入已修改，请重新计算。" : view.result.error || "" }
    Label {
        Layout.fillWidth: true; wrapMode: Text.WordWrap; color: "#4B5563"
        text: !view.stale && view.result.available ? "采样最大 |弯矩|："+(view.result.sampled_max_abs_bending_nm/1e6).toFixed(3)+" MN·m    |剪力|："+(view.result.sampled_max_abs_shear_n/1e6).toFixed(3)+" MN\n艉端残差："+Number(view.result.end_shear_residual_n).toExponential(2)+" N / "+Number(view.result.end_moment_residual_nm).toExponential(2)+" N·m" : ""
    }
    Canvas {
        id: plot; objectName: "loadsCanvas"; Layout.fillWidth: true; Layout.fillHeight: true
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections { target: view; function onResultChanged(){plot.requestPaint()} function onStaleChanged(){plot.requestPaint()} }
        onPaint: {
            let c=getContext("2d");c.reset();c.fillStyle="#F7F9FC";c.fillRect(0,0,width,height)
            let a=view.result.points
            if(view.stale || !view.result.available || !a || a.length<2)return
            let key=quantity.currentIndex===0?"bending_moment_nm":"shear_n",xmin=a[0].x_m,xmax=a[a.length-1].x_m,ymin=0,ymax=0
            for(let p of a){ymin=Math.min(ymin,p[key]/1e6);ymax=Math.max(ymax,p[key]/1e6)}
            let pad=Math.max((ymax-ymin)*0.1,0.001);ymin-=pad;ymax+=pad
            let left=72,top=25,w=width-left-20,h=height-top-45
            if(w<=0||h<=0)return
            function x(v){return left+w*(v-xmin)/(xmax-xmin)}
            function y(v){return top+h*(ymax-v)/(ymax-ymin)}
            c.font="12px sans-serif";c.lineWidth=1
            for(let i=0;i<=5;i++) {
                let v=ymin+(ymax-ymin)*i/5;c.strokeStyle="#D5DEE9";c.beginPath();c.moveTo(left,y(v));c.lineTo(left+w,y(v));c.stroke()
                c.fillStyle="#4B5563";c.fillText(v.toFixed(2),5,y(v)+4);c.fillText((xmin+(xmax-xmin)*i/5).toFixed(1),left+w*i/5-10,top+h+22)
            }
            c.fillText("x / m",width-45,height-5);c.strokeStyle="#4B5563";c.beginPath();c.moveTo(left,y(0));c.lineTo(left+w,y(0));c.stroke()
            c.strokeStyle="#0A84FF";c.lineWidth=2;c.beginPath()
            for(let i=0;i<a.length;i++){let p=a[i];if(i===0)c.moveTo(x(p.x_m),y(p[key]/1e6));else c.lineTo(x(p.x_m),y(p[key]/1e6))}c.stroke()
        }
    }
}
