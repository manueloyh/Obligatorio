"""Pruebas ARM de la integración local. FreeRTOS/drivers simulados, sin placas."""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--compiler', type=Path)
parser.add_argument('--deps', type=Path)
parser.add_argument('--suite', choices=('control', 'adquisicion', 'tareas', 'protocolo', 'final', 'boot_legacy'), default='control')
args = parser.parse_args()
if args.deps:
    sys.path.insert(0, str(args.deps.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_R0, UC_ARM_REG_PC, UC_CPU_ARM_CORTEX_M3

here = Path(__file__).resolve().parent
root = here.parents[1]
compiler = args.compiler
if compiler is None:
    found = sorted(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))
    if not found:
        raise SystemExit('Indicar --compiler con arm-none-eabi-gcc')
    compiler = found[-1]
sources = {
    'control': ['app_control.c'],
    'adquisicion': ['app_adquisicion.c'],
    'tareas': ['app_control.c', 'app_integracion.c', 'app_protocolo.c', 'serial_linea.c', 'app_uart_tx.c'],
    'protocolo': ['app_control.c', 'app_protocolo.c', 'serial_linea.c'],
    'final': ['app_control.c', 'app_integracion.c', 'app_protocolo.c', 'serial_linea.c', 'app_uart_tx.c'],
}
sources['boot_legacy'] = sources['final']
with tempfile.TemporaryDirectory(prefix='app-test-') as temp:
    temp = Path(temp)
    linker = temp/'test.ld'
    linker.write_text('SECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } . = 0x20000000; .data : { *(.data*) } .bss (NOLOAD) : { *(.bss*) *(COMMON) } . = ALIGN(8); end = .; _end = .; }')
    elf = temp/'test.elf'
    cmd = [str(compiler), '-mcpu=cortex-m3', '-mthumb', '-std=c11', '-O1', '-g',
           '-Wall', '-Wextra', '-Werror', '-ffreestanding', '-fno-builtin', '-nostdlib',
           '--specs=nano.specs', '-Wl,-e,test_main', '-T'+str(linker)]
    for inc in ('tests/app/fakes', 'Proyecto/App/Inc', 'Proyecto/Drivers/us015/Inc',
                'Proyecto/Drivers/led/Inc', 'Proyecto/Drivers/boton/Inc', 'Proyecto/Drivers/uart/Inc'):
        cmd += ['-I'+str(root/inc)]
    cmd += [str(here/('test_'+args.suite+'.c'))]
    cmd += [str(root/'Proyecto/App/Src'/source) for source in sources[args.suite]]
    cmd += ['-Wl,--start-group', '-lc', '-lgcc', '-lnosys', '-Wl,--end-group', '-o', str(elf)]
    subprocess.run(cmd, check=True)
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    uc.mem_map(0x10000, 0x100000)
    uc.mem_map(0x20000000, 0x40000)
    with elf.open('rb') as stream:
        parsed = ELFFile(stream)
        for section in parsed.iter_sections():
            if section['sh_flags'] & 2 and section['sh_type'] != 'SHT_NOBITS' and section.data():
                uc.mem_write(section['sh_addr'], section.data())
        symbols = {s.name: s['st_value'] for s in parsed.get_section_by_name('.symtab').iter_symbols()}
    uc.reg_write(UC_ARM_REG_SP, 0x2003fff0)
    uc.reg_write(UC_ARM_REG_LR, 0x100001)
    uc.emu_start(symbols['test_main'] | 1, 0x100000, count=3000000)
    def read(name):
        return struct.unpack('<I', uc.mem_read(symbols[name], 4))[0]
    checks, failed = read('test_checks'), read('test_failed_line')
    print(f'{args.suite}: {checks} comprobaciones; primera linea fallida: {failed}')
    if failed or not checks or uc.reg_read(UC_ARM_REG_R0) or uc.reg_read(UC_ARM_REG_PC) != 0x100000:
        raise SystemExit(1)
