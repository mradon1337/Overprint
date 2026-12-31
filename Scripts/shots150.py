"""Eye-level cameras (cells of layout 2) of the new and the lengthened places: prints the -OPShots= value; a list of names keeps only those."""
import sys
V = '''sch1 67.5 27.5 90;sch2 61 47.7 -90;sch3 67.5 36.8 185;prz1 42.5 78.5 -90;prz2 42.5 70.5 90;war1 66.5 108.7 -3;war2 86 108.4 180;war3 74 109 -70
tar1 122.5 29 -90;tar2 117 14.5 0;tar3 123.5 13 180;tar4 122.5 17 90;targ1 35 17 170;targ2 20 29.5 -45;along1 38 23 0;along2 57 22 180;dzie1 60 13 40;dzie2 71 24 -140
baza1 3 49 50;baza2 15.5 69 -120;sitea1 90 32 -45;sitea2 113 12.5 150;sitea3 90 13 40;heaven1 113.5 21 -120;podwa1 123.5 50 -90;podwa2 122 32 90
zjazd1 37.5 50 150;zjazd2 17 60 0;rynek1 40 61 15;rynek2 75.5 69.5 190;zaulek1 40 50 0;zaulek2 75 50 180;plac1 78 49 45;plac2 90 67.5 -135;garaz1 117 64 -45;garaz2 129 53 135;przej1 93 53.5 0
podwb1 127.5 70 90;podwb2 127.5 88 -110;ark1 89.5 72 60;ark2 102 81 -135;kreta1 36 103 0;kreta2 60 102 0;kreta3 87 104.5 180;sklad1 20.5 87.5 50;sklad2 31 101 -130;szew1 40 81 0;rzez1 58 86 0;rzez2 69 85 190;sklep1 74 86 -20
siteb1 90 107 -45;siteb2 111 84 140;siteb3 90 85.5 35;studnia1 102 89 130;balkon1 106 105.5 -60;short_a 89.5 46 -90;okno1 60 57.5 -100;bramab 120.5 85 180;piwn1 35 42 180;kantor1 38 15.5 0'''
v = [t.split() for l in V.split('\n') for t in l.split(';')]
if len(sys.argv) > 1: v = [t for t in v if any(t[0].startswith(a) for a in sys.argv[1:])]
print(';'.join('%s,%s,%s,165,%s,-3' % tuple(t) for t in v))
