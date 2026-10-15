"""Compila y ejecuta el C real para ARM con dependencias simuladas. Sin placa."""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--compiler', type=Path)
parser.add_argument('--deps', type=Path)
parser.add_argument('--port', action='store_true')
args = parser.parse_args()
if args.deps:
    sys.path.insert(0, str(args.deps.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_CPU_ARM_CORTEX_M3

here = Path(__file__).resolve().parent
root = here.parents[1]
compiler = args.compiler
if compiler is None:
    found = list(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))
    if not found:
        raise SystemExit('Indicar --compiler con arm-none-eabi-gcc')
    compiler = found[-1]
with tempfile.TemporaryDirectory(prefix='boton-test-') as temp:
    temp = Path(temp)
    ld = temp/'test.ld'
    ld.write_text('SECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } . = 0x20000000; .data : { *(.data*) } .bss (NOLOAD) : { *(.bss*) *(COMMON) } }')
    elf = temp/'test.elf'
    name = 'port_boton' if args.port else 'boton'
    case = 'test_port.c' if args.port else 'test_driver.c'
    cmd = [str(compiler), '-mcpu=cortex-m3', '-mthumb', '-std=c11', '-O1', '-g',
           '-ffreestanding', '-fno-builtin', '-nostdlib', '-Wall', '-Wextra', '-Werror',
           '-Wl,-e,test_main', '-T'+str(ld), '-I'+str(here/'fakes'),
           '-I'+str(root/'tests/us015/fakes'), '-I'+str(root/'Proyecto/Drivers/boton/Inc'),
           str(here/case), str(root/'Proyecto/Drivers/boton/Src'/f'{name}.c'), '-lgcc', '-o', str(elf)]
    subprocess.run(cmd, check=True)
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    uc.mem_map(0x10000, 0x10000)
    uc.mem_map(0x20000000, 0x20000)
    with elf.open('rb') as stream:
        parsed = ELFFile(stream)
        for section in parsed.iter_sections():
            if section['sh_flags'] & 2 and section['sh_type'] != 'SHT_NOBITS' and section.data():
                uc.mem_write(section['sh_addr'], section.data())
        symbols = {s.name: s['st_value'] for s in parsed.get_section_by_name('.symtab').iter_symbols()}
    uc.reg_write(UC_ARM_REG_SP, 0x2001fff0)
    uc.reg_write(UC_ARM_REG_LR, 0x1f001)
    uc.emu_start(symbols['test_main'] | 1, 0x1f000, count=2000000)
    checks = struct.unpack('<I', uc.mem_read(symbols['test_checks'], 4))[0]
    failed = struct.unpack('<I', uc.mem_read(symbols['test_failed_line'], 4))[0]
    print(f'Comprobaciones: {checks}; primera linea fallida: {failed}')
    if failed or not checks or uc.reg_read(UC_ARM_REG_R0):
        raise SystemExit(1)
    print('OK: EXTI PB13, ambos flancos, pull-up, prioridad y linea compartida.' if args.port else
          'OK: contrato, rebotes, mantenido, arranque apretado, timeout total, semaforo agrupado y wrap de tick.')
