
import subprocess,os
B='C:\\Users\\Sam\\Documents\\ConcreteMaze'; E='C:\\Users\\Sam\\Epic Games\\UE_5.9\\Engine\\Build\\BatchFiles\\RunUAT.bat'
with open(B+'\\scripts\\package.log','w') as o:
    c=subprocess.run(['cmd','/c',E,'BuildCookRun','-project=C:\\Users\\Sam\\AppData\\Local\\Temp\\maze_rel\\ConcreteMaze.uproject','-noP4','-platform=Win64','-clientconfig=Shipping','-build','-cook','-stage','-pak','-iostore','-compressed','-package','-archive','-archivedirectory='+B+'\\installer\\build','-prereqs','-nodebuginfo','-nocompileeditor','-utf8output','-unattended'],stdout=o,stderr=subprocess.STDOUT,creationflags=0x08000000).returncode
    o.write('\nPACKAGE EXIT %d\n'%c)
