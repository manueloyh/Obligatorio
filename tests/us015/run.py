"""Compila los drivers reales para ARM y ejecuta sus contratos con RTOS/ports falsos.
Requiere Python, unicorn y pyelftools. No accede al ST-Link ni modifica firmware.
"""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

parser=argparse.ArgumentParser()
parser.add_argument('--compiler',type=Path)
parser.add_argument('--port',action='store_true',help='Probar el port real con registros/HAL simulados')
parser.add_argument('--deps',type=Path,help='Directorio opcional con unicorn/pyelftools')
args=parser.parse_args()
if args.deps: sys.path.insert(0,str(args.deps.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_R0,UC_CPU_ARM_CORTEX_M3

here=Path(__file__).resolve().parent
root=here.parents[1]
compiler=args.compiler
if compiler is None:
    candidates=list(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))
    if not candidates: raise SystemExit('Indicar --compiler con la ruta de arm-none-eabi-gcc')
    compiler=candidates[-1]
with tempfile.TemporaryDirectory(prefix='us015-contract-') as tmp:
    tmp=Path(tmp)
    ld=tmp/'test.ld'
    ld.write_text('SECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } . = 0x20000000; .data : { *(.data*) } .bss (NOLOAD) : { *(.bss*) *(COMMON) } }')
    elf=tmp/'test.elf'
    command=[str(compiler),'-mcpu=cortex-m3','-mthumb','-std=c11','-O1','-g',
             '-ffreestanding','-fno-builtin','-nostdlib','-Wall','-Wextra',
             '-Wl,-e,test_main','-T'+str(ld),'-I'+str(here/'fakes')]
    for driver in ('us015','uart'):
        command+=['-I'+str(root/'Proyecto/Drivers'/driver/'Inc')]
    if args.port:
        command += ['-DSTM32F103xB','-DUSE_HAL_DRIVER','-DOBLIGATORIO_NVIC_PRIO_BITS=3U']
        for inc in ('Core/Inc','Drivers/STM32F1xx_HAL_Driver/Inc','Drivers/CMSIS/Include','Drivers/CMSIS/Device/ST/STM32F1xx/Include'):
            command += ['-I'+str(root/inc)]
        command += [str(here/'test_port.c'),str(root/'Proyecto/Drivers/us015/Src/port_us015.c')]
    else:
        command += [str(here/'test_driver.c'),str(root/'Proyecto/Drivers/us015/Src/us015.c'),
                    str(root/'Proyecto/Drivers/uart/Src/uart_driver.c')]
    command += ['-lgcc','-o',str(elf)]
    subprocess.run(command,check=True)
    uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    uc.mem_map(0x10000,0x10000)
    uc.mem_map(0x20000000,0x20000)
    if args.port:
        uc.mem_map(0x40000000,0x30000)
    with elf.open('rb') as f:
        parsed=ELFFile(f)
        for section in parsed.iter_sections():
            if section['sh_flags'] & 2 and section['sh_type']!='SHT_NOBITS' and section.data():
                uc.mem_write(section['sh_addr'],section.data())
        symbols={s.name:s['st_value'] for s in parsed.get_section_by_name('.symtab').iter_symbols()}
    uc.reg_write(UC_ARM_REG_SP,0x2001fff0)
    uc.reg_write(UC_ARM_REG_LR,0x1f001)
    uc.emu_start(symbols['test_main'] | 1,0x1f000,count=2000000)
    checks=struct.unpack('<I',uc.mem_read(symbols['test_checks'],4))[0]
    failed=struct.unpack('<I',uc.mem_read(symbols['test_failed_line'],4))[0]
    print(f'Comprobaciones: {checks}; primera linea fallida: {failed}')
    if failed or not checks or uc.reg_read(UC_ARM_REG_R0): raise SystemExit(1)
    print('OK: port real, capturas, IRQ tardia, ausencia, desborde, recuperacion y limpieza.' if args.port else 'OK: contratos, timeout total, recuperacion, dato intacto ante error, avisos viejos, wrap de tick y copia/limite de cola UART.')
