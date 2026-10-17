"""Compila cada port con main.h prohibido y comprueba el mapeo frente a CubeMX."""
from pathlib import Path
import argparse,re,subprocess
parser=argparse.ArgumentParser()
parser.add_argument('--compiler',type=Path)
args=parser.parse_args()
here=Path(__file__).resolve().parent
root=here.parents[1]
cc=args.compiler
if cc is None:
    found=sorted(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))
    if not found: raise SystemExit('Indicar --compiler con arm-none-eabi-gcc')
    cc=found[-1]
incs=['tests/ports/sin_main','Core/Inc','Drivers/STM32F1xx_HAL_Driver/Inc',
      'Drivers/CMSIS/Include','Drivers/CMSIS/Device/ST/STM32F1xx/Include']
ports=sorted((root/'Proyecto/Drivers').glob('*/Src/port_*.c'))
for port in ports:
    cmd=[str(cc),'-mcpu=cortex-m3','-mthumb','-std=c11','-Wall','-Wextra','-Werror','-fsyntax-only',
         '-DSTM32F103xB','-DUSE_HAL_DRIVER','-DOBLIGATORIO_NVIC_PRIO_BITS=3U']
    cmd+=['-I'+str(root/inc) for inc in incs]+['-I'+str(port.parent.parent/'Inc')]
    subprocess.run(cmd+[str(port)],check=True)
    # Dependencias transitivas: main.h en cualquier ruta o App invalidan la capa.
    dep=subprocess.check_output([arg for arg in cmd if arg!='-fsyntax-only']+['-M',str(port)],text=True)
    if re.search(r'[/\\]main\.h(?:\s|$)',dep) or re.search(r'Proyecto[/\\]App[/\\]',dep):
        raise SystemExit(f'Dependencia de aplicacion encontrada en {port.name}')
    print(port.name+': compila sin main.h ni headers de App')
ioc=(root/'Obligatorio.ioc').read_text(encoding='utf-8')
for folder,stem,label in (('led','LED','LED'),('boton','BOTON','BOTON'),('us015','US015_ECHO','US015_ECHO'),('us015','US015_TRIG','US015_TRIG')):
    source=(root/f'Proyecto/Drivers/{folder}/Src/port_{folder}.c').read_text(encoding='utf-8')
    gpio=re.search(r'#define\s+PORT_'+stem+r'_GPIO\s+GPIO([A-Z])\b',source)
    pin=re.search(r'#define\s+PORT_'+stem+r'_PIN\s+GPIO_PIN_(\d+)\b',source)
    if not gpio or not pin: raise SystemExit('Falta mapeo privado para '+stem)
    expected=f'P{gpio[1]}{pin[1]}.GPIO_Label={label}'
    if expected not in ioc.splitlines(): raise SystemExit('Port e IOC difieren: '+expected)
    print(stem+': coincide con IOC ('+f'P{gpio[1]}{pin[1]}'+')')
