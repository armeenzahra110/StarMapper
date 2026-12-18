// StarMapper Optical Baffle
//All dimensions in mm
fov = 20; //full field of view in degrees
bore = 9; //inner diameter
wall = 2; //wall thickness
chip_h = 0.9;                  // sensor chip height
length = bore/(2*tan(fov/2)) + chip_h;
flange_d=15; //flange diameter
flange_h=2.6; //flange thickness
pocket_d = 10.4;
pocket_h= 2.2;

 color("#505050"){
difference(){
    union(){
        cylinder(d = bore + 2*wall, h=length, $fn = 100);
        cylinder (d= flange_d, h=flange_h, $fn=100);
    }
    translate ([0,0,-1])
        cylinder(d= bore, h=length + 2, $fn=100);
    translate ([0,0,-1]) 
        cylinder(d= pocket_d, h=pocket_h + 1, $fn=100);
}
}


for (i = [1:3]) {
  h  =i*length/4;
    open_d = bore*(h-chip_h)/(length-chip_h) + 1;
    ring_h = (bore - open_d)/2;
    translate ([0,0,h-ring_h])
        difference() {
            cylinder(d=bore+1, h=ring_h, $fn=100);
            translate([0,0,-1])
                cylinder(d1 = bore+2, d2 = open_d - 2,
            h=ring_h + 2, $fn=100);
        }
    }
    
   
       
    