"""Build ARM aislado y repetible desde un clon, sin CubeIDE/Debug ni hardware.
Usa include paths de .cproject y los fuentes presentes; no regenera IOC.
"""
import argparse
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import xml.etree.ElementTree as ET

parser=argparse.ArgumentParser()
parser.add_argument('--compiler',type=Path)
parser.add_argument('--modes',type=int,nargs='+',default=[7,8,9])
args=parser.parse_args()
root=Path(__file__).resolve().parents[2]
compiler=args.compiler
if compiler is None:
    found=sorted(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))
    if not found: raise SystemExit('Indicar --compiler con arm-none-eabi-gcc')
    compiler=found[-1]
configuration=ET.parse(root/'.cproject').findall('.//configuration')[0]
includes=[]
for option in configuration.findall('.//option'):
    if option.get('valueType')=='includePath':
        includes += ['-I'+str(root/value.get('value').removeprefix('../'))
                     for value in option.findall('listOptionValue')]
common=[str(compiler),'-mcpu=cortex-m3','-mthumb','-mfloat-abi=soft','-std=gnu11',
        '-g3','-O0','-DDEBUG','-DUSE_HAL_DRIVER','-DSTM32F103xB',
        '-DOBLIGATORIO_NVIC_PRIO_BITS=3U','-ffunction-sections','-fdata-sections',
        '-Wall','--specs=nano.specs']+includes
sources=[]
for folder in ('Core/Src','Proyecto/App/Src','Drivers/STM32F1xx_HAL_Driver/Src',
               'Middlewares/Third_Party/FreeRTOS/Source',
               'Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS',
               'Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM3'):
    sources.extend((root/folder).glob('*.c'))
sources.extend((root/'Proyecto/Drivers').glob('*/Src/*.c'))
sources.extend((root/'Core/Startup').glob('*.s'))
sources.append(root/'Middlewares/Third_Party/FreeRTOS/Source/portable/MemMang/heap_4.c')
apps=sorted((root/'Proyecto/App/Src').glob('*.c'))
for mode in range(1,10):
    for source in apps:
        subprocess.run(common+['-Wextra','-Werror','-DAPP_PRUEBA_ACTIVA='+str(mode),
                               '-fsyntax-only',str(source)],check=True)
print('Syntax: nueve modos App con Wall/Wextra/Werror.',flush=True)
for source in apps:
    deps=subprocess.check_output(common+['-M',str(source)],text=True)
    if 'stm32f1xx_hal.h' in deps or '/main.h' in deps or '\\main.h' in deps:
        raise SystemExit('Dependencia de hardware en '+source.name)
print('Capas: App sin HAL/main.h transitivos.',flush=True)
for mode in args.modes:
    if mode not in range(1,10): raise SystemExit('Modo fuera de1..9')
    output=root/'build/verificacion-integracion'/str(mode)
    output.mkdir(parents=True,exist_ok=True)
    def compile_source(source):
        obj=output/('_'.join(source.relative_to(root).parts)+'.o')
        flags=['-Wextra','-Werror'] if source.is_relative_to(root/'Proyecto') else []
        if source.suffix=='.s': flags+=['-x','assembler-with-cpp']
        subprocess.run(common+flags+['-fstack-usage','-DAPP_PRUEBA_ACTIVA='+str(mode),
                                    '-c',str(source),'-o',str(obj)],check=True)
        return obj
    with ThreadPoolExecutor(max_workers=4) as pool:
        objects=list(pool.map(compile_source,sorted(set(sources))))
    elf=output/'Obligatorio.elf'
    subprocess.run([str(compiler),'-mcpu=cortex-m3','-mthumb','-mfloat-abi=soft',
        '-T'+str(root/'STM32F103C8TX_FLASH.ld'),'--specs=nosys.specs','--specs=nano.specs',
        '-Wl,--gc-sections','-Wl,-Map='+str(output/'Obligatorio.map'),'-static',
        '-o',str(elf)]+list(map(str,objects))+['-Wl,--start-group','-lc','-lm','-Wl,--end-group'],check=True)
    print('Build modo '+str(mode)+':',flush=True)
    subprocess.run([str(compiler.with_name('arm-none-eabi-size.exe')),str(elf)],check=True)
