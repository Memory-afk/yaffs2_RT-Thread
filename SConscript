# RT-Thread building script for component

from building import *

cwd = GetCurrentDir()

src = Split("""
dfs_yaffs_s.c
yaffs_flashif.c
yaffs_osglue.c
""")

comm = Glob('direct/*.c')
direct = Glob('core/*.c')

if GetDepend('RT_USING_DFS_V2'):
    src += Glob('dfs_yaffs_v2.c')
elif GetDepend('RT_USING_DFS_V1'):
    src += Glob('dfs_yaffs_v1.c')

src = src + comm + direct

depend = ['RT_USING_DFS', 'RT_USING_MTD_NAND', 'PKG_USING_DFS_YAFFS']
CPPPATH = [cwd + '/direct', cwd + '/core']

group = DefineGroup('yaffs', src , depend = depend, CPPPATH = CPPPATH)

Return('group')
