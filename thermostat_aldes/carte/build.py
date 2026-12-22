import pcbnew
L="/usr/share/kicad/footprints/"
B=pcbnew.BOARD()
mm=pcbnew.FromMM
def P(x,y): return pcbnew.VECTOR2I(mm(x),mm(y))
ds=B.GetDesignSettings()
ds.m_TrackMinWidth=mm(0.2); ds.m_MinClearance=mm(0.2); ds.m_ViasMinSize=mm(0.6); ds.m_MinThroughDrill=mm(0.3)
ds.m_CopperEdgeClearance=mm(0.3)
nc=ds.m_NetSettings.m_DefaultNetClass
nc.SetClearance(mm(0.2)); nc.SetTrackWidth(mm(0.3)); nc.SetViaDiameter(mm(0.7)); nc.SetViaDrill(mm(0.35))
nets={}
def net(n):
    if n not in nets:
        ni=pcbnew.NETINFO_ITEM(B,n); B.Add(ni); nets[n]=ni
    return nets[n]
def add(lib,name,ref,x,y,rot,val,padnets):
    f=pcbnew.FootprintLoad(L+lib+".pretty",name)
    f.SetReference(ref); f.SetValue(val)
    B.Add(f); f.SetPosition(P(x,y)); f.SetOrientationDegrees(rot)
    for p in f.Pads():
        n=padnets.get(p.GetNumber())
        if n: p.SetNet(net(n))
    f.Value().SetVisible(False)
    f.Reference().SetVisible(False)
    return f
TB="TerminalBlock_Phoenix_PT-1,5-2-3.5-H_1x02_P3.50mm_Horizontal"
add("Connector_PinSocket_2.54mm","PinSocket_1x07_P2.54mm_Vertical","J1",4,5,0,"XIAO_G",{"2":"D1","3":"D2"})
add("Connector_PinSocket_2.54mm","PinSocket_1x07_P2.54mm_Vertical","J2",19.24,5,0,"XIAO_D",{"2":"GND","3":"3V3"})
add("Package_SO","SOP-4_3.8x4.1mm_P2.54mm","U1",12.0,8,0,"EL357N",{"1":"A1","2":"GND","3":"E1","4":"C1"})
add("Package_SO","SOP-4_3.8x4.1mm_P2.54mm","U2",12.0,16,0,"EL357N",{"1":"A2","2":"GND","3":"E2","4":"C2"})
add("Resistor_SMD","R_0805_2012Metric","R1",6.75,6.0,270,"470",{"1":"A1","2":"D1"})
add("Resistor_SMD","R_0805_2012Metric","R2",6.75,12.6,90,"470",{"1":"A2","2":"D2"})
add("TerminalBlock_Phoenix",TB,"J3",30,7,90,"BOUTON+",{"1":"E1","2":"C1"})
add("TerminalBlock_Phoenix",TB,"J4",30,16,90,"BOUTON-",{"1":"E2","2":"C2"})
add("TerminalBlock_Phoenix",TB,"J5",30,25,90,"PILE",{"1":"VBAT","2":"GND"})
add("Diode_SMD","D_SMA","D1",16,27,0,"M7",{"1":"3V3","2":"VBAT"})
add("Capacitor_SMD","C_1206_3216Metric","C1",9.5,27,180,"100uF",{"1":"3V3","2":"GND"})
def trk(pts,n,layer=pcbnew.F_Cu,w=0.3):
    for (x1,y1),(x2,y2) in zip(pts,pts[1:]):
        t=pcbnew.PCB_TRACK(B); t.SetStart(P(x1,y1)); t.SetEnd(P(x2,y2)); t.SetWidth(mm(w)); t.SetLayer(layer); t.SetNet(net(n)); B.Add(t)
def via(x,y,n):
    v=pcbnew.PCB_VIA(B); v.SetPosition(P(x,y)); v.SetWidth(mm(0.7)); v.SetDrill(mm(0.35)); v.SetNet(net(n)); B.Add(v)
# commandes
trk([(4,7.54),(6.75,6.91)],"D1")
trk([(6.75,5.09),(9.25,5.09),(9.25,6.73)],"A1")
trk([(4,10.08),(6.75,11.69)],"D2")
trk([(6.75,13.51),(9.25,13.51),(9.25,14.73)],"A2")
# GND optos -> vias
trk([(9.25,9.27),(9.25,10.6)],"GND"); via(9.25,10.6,"GND")
trk([(9.25,17.27),(9.25,18.6)],"GND"); via(9.25,18.6,"GND")
# sorties
trk([(14.75,6.73),(16.0,6.27),(26.5,6.27),(30,3.5)],"C1")
trk([(14.75,9.27),(16.0,8.81),(27,8.81),(28.8,7),(30,7)],"E1")
trk([(14.75,14.73),(16.0,13.89),(26.5,13.89),(30,12.5)],"C2")
trk([(14.75,17.27),(16.0,16.43),(27,16.43),(28.6,16),(30,16)],"E2")
# alimentation
trk([(19.24,10.08),(16.6,11.35),(16.6,24.6),(14,24.6)],"3V3",pcbnew.B_Cu,0.4); via(14,24.6,"3V3")
trk([(14,24.6),(14,27)],"3V3",w=0.4)
trk([(14,27),(10.97,27)],"3V3",w=0.4)
trk([(18,27),(28,27),(30,25)],"VBAT",w=0.4)
trk([(8.03,27),(6.4,27)],"GND",w=0.4); via(6.4,27,"GND")
# contour
W,H=36,30
def edge(x1,y1,x2,y2):
    s=pcbnew.PCB_SHAPE(B); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(P(x1,y1)); s.SetEnd(P(x2,y2)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); B.Add(s)
for a,b in [((0,0),(W,0)),((W,0),(W,H)),((W,H),(0,H)),((0,H),(0,0))]: edge(*a,*b)
# plan de masse face arriere
z=pcbnew.ZONE(B); z.SetLayer(pcbnew.B_Cu); z.SetNet(net("GND"))
ol=z.Outline(); ol.NewOutline()
for x,y in [(0.3,0.3),(W-0.3,0.3),(W-0.3,H-0.3),(0.3,H-0.3)]: ol.Append(mm(x),mm(y))
z.SetLocalClearance(mm(0.3)); z.SetMinThickness(mm(0.25)); z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
B.Add(z)
# serigraphie
def txt(s,x,y,size=0.9,layer=pcbnew.F_SilkS,rot=0):
    t=pcbnew.PCB_TEXT(B); t.SetText(s); t.SetPosition(P(x,y)); t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size),mm(size))); t.SetTextThickness(mm(0.15)); t.SetTextAngleDegrees(rot); B.Add(t)
def rect(x1,y1,x2,y2):
    for a,b in [((x1,y1),(x2,y1)),((x2,y1),(x2,y2)),((x2,y2),(x1,y2)),((x1,y2),(x1,y1))]:
        s=pcbnew.PCB_SHAPE(B); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(P(*a)); s.SetEnd(P(*b)); s.SetLayer(pcbnew.F_SilkS); s.SetWidth(mm(0.12)); B.Add(s)
txt("USB",11.62,1.2)
rect(2.72,2.12,20.52,23.12)
txt("XIAO",11.62,21.6,0.9)
txt("BOUTON +",23.3,1.6,0.8); txt("+",27.0,3.5,1.2); txt("-",27.0,7.0,1.2)
txt("BOUTON -",23.3,10.6,0.8); txt("+",27.0,12.5,1.2); txt("-",27.0,16.0,1.2)
txt("PILE 3,6V",23.3,19.6,0.8); txt("-",27.0,21.5,1.2); txt("+",27.0,25.0,1.2)
txt("R1",8.0,4.0,0.8); txt("R2",8.3,12.1,0.8); txt("U1",12.0,11.2,0.8); txt("U2",12.0,19.2,0.8)
txt("D1",16,29.0,0.8); txt("K",12.3,25.6,0.8); txt("C1",9.5,29.0,0.8)
txt("Thermostat Aldes Zigbee",18,15,1.0,pcbnew.B_SilkS)

pcbnew.SaveBoard("thermostat_aldes.kicad_pcb",B)
print("ok")
