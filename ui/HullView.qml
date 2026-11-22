import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: view
    property var stations: []
    property real draught: -1
    property real trimSlope: 0
    property var openings: []
    property var armament: []
    RowLayout {
        ComboBox {
            id: mode; font.pixelSize: 11; implicitHeight: 28; Layout.preferredWidth: 170
            model: ["立体线框（拖动旋转）", "俯视", "侧视", "横剖面"]
            onCurrentIndexChanged: canvas.requestPaint()
            background: Rectangle { implicitHeight: 28; radius: 6; color: "#F7F9FC"; border.color: "#DCE3EC"; border.width: 1 }
        }
        Label { text: "灰色：型线  /  蓝色：计算水线"; color: "#6B7280"; font.pixelSize: 10 }
    }
    Canvas {
        id: canvas; objectName: "hullCanvas"
        Layout.fillWidth: true; Layout.fillHeight: true
        property real yaw: -0.3
        property real pitch: 0.5
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onYawChanged: requestPaint()
        onPitchChanged: requestPaint()
        Connections { target: view; function onStationsChanged() { canvas.requestPaint() } function onDraughtChanged() { canvas.requestPaint() } function onTrimSlopeChanged() { canvas.requestPaint() } function onOpeningsChanged() { canvas.requestPaint() } function onArmamentChanged() { canvas.requestPaint() } }
        MouseArea {
            anchors.fill: parent
            property real lastX: 0; property real lastY: 0
            onPressed: function(mouse) { lastX=mouse.x;lastY=mouse.y }
            onPositionChanged: function(mouse) {
                if(pressed && mode.currentIndex===0) {canvas.yaw+=(mouse.x-lastX)*0.008;canvas.pitch=Math.max(-1.5,Math.min(1.5,canvas.pitch+(mouse.y-lastY)*0.008));lastX=mouse.x;lastY=mouse.y}
            }
        }
        onPaint: {
            let c=getContext("2d");c.reset();c.fillStyle="#E9EEF5";c.fillRect(0,0,width,height)
            c.strokeStyle="#DCE3EC";c.lineWidth=1
            for(let gx=0;gx<width;gx+=40){c.beginPath();c.moveTo(gx,0);c.lineTo(gx,height);c.stroke()}
            for(let gy=0;gy<height;gy+=40){c.beginPath();c.moveTo(0,gy);c.lineTo(width,gy);c.stroke()}
            let ss=view.stations
            if(!ss || ss.length<2 || width<80 || height<80) return
            let origin=(ss[0].x_m+ss[ss.length-1].x_m)/2
            function project(x,y,z) {
                x-=origin
                if(mode.currentIndex===1)return [x,-y]
                if(mode.currentIndex===2)return [x,-z]
                if(mode.currentIndex===3)return [y,-z]
                let a=x*Math.cos(yaw)-y*Math.sin(yaw),b=x*Math.sin(yaw)+y*Math.cos(yaw)
                return [a,b*Math.sin(pitch)-z*Math.cos(pitch)]
            }
            let xmin=Infinity,xmax=-Infinity,ymin=Infinity,ymax=-Infinity
            for(let s of ss)for(let o of s.offsets)for(let sign of [-1,1]) {
                let p=project(s.x_m,sign*o.half_breadth_m,o.z_m)
                xmin=Math.min(xmin,p[0]);xmax=Math.max(xmax,p[0]);ymin=Math.min(ymin,p[1]);ymax=Math.max(ymax,p[1])
            }
            for(let v of view.openings.concat(view.armament)) {
                let p=project(v.x_m,v.y_m,v.z_m)
                xmin=Math.min(xmin,p[0]);xmax=Math.max(xmax,p[0]);ymin=Math.min(ymin,p[1]);ymax=Math.max(ymax,p[1])
            }
            let scale=Math.min((width-60)/Math.max(xmax-xmin,0.01),(height-60)/Math.max(ymax-ymin,0.01))
            function point(x,y,z) {let p=project(x,y,z);return [width/2+(p[0]-(xmin+xmax)/2)*scale,height/2+(p[1]-(ymin+ymax)/2)*scale]}
            function trace(points) {
                if(points.length<2)return
                c.beginPath()
                for(let i=0;i<points.length;i++){let p=point(points[i][0],points[i][1],points[i][2]);if(i===0)c.moveTo(p[0],p[1]);else c.lineTo(p[0],p[1])}
                c.stroke()
            }
            c.strokeStyle="#6B7280";c.lineWidth=1
            for(let i=0;i<ss.length;i+=Math.max(1,Math.floor(ss.length/20))) {
                let s=ss[i],points=[]
                for(let j=s.offsets.length-1;j>=0;j--) {let o=s.offsets[j];points.push([s.x_m,-o.half_breadth_m,o.z_m])}
                for(let o of s.offsets) points.push([s.x_m,o.half_breadth_m,o.z_m])
                trace(points)
            }
            if(mode.currentIndex!==3) {
                c.strokeStyle="#C9D4E2"
                for(let j=0;j<ss[0].offsets.length;j+=Math.max(1,Math.floor(ss[0].offsets.length/10)))for(let sign of [-1,1]) {
                    let points=[];for(let s of ss){let o=s.offsets[j];if(o)points.push([s.x_m,sign*o.half_breadth_m,o.z_m])}trace(points)
                }
            }
            if(view.draught>=0) {
                c.strokeStyle="#0A84FF";c.lineWidth=2
                for(let sign of [-1,1]) {
                    let points=[]
                    for(let s of ss)for(let j=1;j<s.offsets.length;j++) {
                        let a=s.offsets[j-1],b=s.offsets[j]
                        let localDraft=view.draught+view.trimSlope*(s.x_m-origin)
                        if(a.z_m<=localDraft && localDraft<=b.z_m) {
                            let y=a.half_breadth_m+(b.half_breadth_m-a.half_breadth_m)*(localDraft-a.z_m)/(b.z_m-a.z_m)
                            points.push([s.x_m,sign*y,localDraft]);break
                        }
                    }
                    trace(points)
                }
            }
            c.font="11px sans-serif"
            for(let opening of view.openings) {
                let p=point(opening.x_m,opening.y_m,opening.z_m)
                c.fillStyle="#B45309";c.beginPath();c.arc(p[0],p[1],4,0,2*Math.PI);c.fill();c.fillText(opening.name,p[0]+7,p[1]-5)
            }
            for(let battery of view.armament) {
                let p=point(battery.x_m,battery.y_m,battery.z_m)
                c.fillStyle="#7C3AED";c.fillRect(p[0]-5,p[1]-5,10,10);c.fillText(battery.name+" / "+battery.mount_count+" 座",p[0]+8,p[1]-8)
            }
            c.fillStyle="#4B5563";c.fillText("圆点：开口；方块：炮组重心（非实际外形） · x：艏 → 艉",15,height-12)
        }
    }
}
