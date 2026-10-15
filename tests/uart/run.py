"""C real compilado para ARM; RTOS/HAL simulados. Nunca accede a la placa."""
import argparse
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument('--deps', type=Path)
parser.add_argument('--compiler', type=Path)
parser.add_argument('--suite', choices=('driver', 'port', 'parser'), default='driver')
args = parser.parse_args()
if args.deps:
    sys.path.insert(0, str(args.deps.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_SP, UC_ARM_REG_LR, UC_CPU_ARM_CORTEX_M3
here = Path(__file__).resolve().parent
root = here.parents[1]
compiler = args.compiler
if compiler is None:
    compiler = sorted(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))[-1]
with tempfile.TemporaryDirectory(prefix='uart-test-') as temp:
    temp = Path(temp)
    ld = temp/'test.ld'
    ld.write_text('SECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .ARM.exidx : { *(.ARM.exidx*) } . = 0x20000000; .data : { *(.data*) } .bss (NOLOAD) : { *(.bss*) *(COMMON) } . = ALIGN(8); end = .; _end = .; }')
    elf = temp/'test.elf'
    cmd = [str(compiler), '-mcpu=cortex-m3', '-mthumb', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror', '-ffreestanding', '-fno-builtin', '-nostdlib', '--specs=nano.specs', '-Wl,-e,test_main', '-T'+str(ld)]
    for inc in ('tests/uart/fakes', 'tests/us015/fakes', 'Proyecto/Drivers/uart/Inc', 'Proyecto/App/Inc'):
        cmd += ['-I'+str(root/inc)]
    if args.suite == 'port':
        cmd += ['-I'+str(root/'tests/ports/sin_main')]
        cmd += ['-DSTM32F103xB', '-DUSE_HAL_DRIVER', '-DOBLIGATORIO_NVIC_PRIO_BITS=3U']
        for inc in ('Core/Inc', 'Drivers/STM32F1xx_HAL_Driver/Inc', 'Drivers/CMSIS/Include', 'Drivers/CMSIS/Device/ST/STM32F1xx/Include'):
            cmd += ['-I'+str(root/inc)]
        source = 'Proyecto/Drivers/uart/Src/port_uart_driver.c'
    elif args.suite == 'parser':
        source = 'Proyecto/App/Src/serial_prueba.c'
    else:
        source = 'Proyecto/Drivers/uart/Src/uart_driver.c'
    cmd += [str(here/('test_'+args.suite+'.c')), str(root/source), '-Wl,--start-group', '-lc', '-lgcc', '-lnosys', '-Wl,--end-group', '-o', str(elf)]
    subprocess.run(cmd, check=True)
    uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
    uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    uc.mem_map(0x10000, 0x100000)
    uc.mem_map(0x20000000, 0x40000)
    if args.suite == 'port':
        uc.mem_map(0x40000000, 0x30000)
    with elf.open('rb') as stream:
        parsed = ELFFile(stream)
        for section in parsed.iter_sections():
            if section['sh_flags'] & 2 and section['sh_type'] != 'SHT_NOBITS' and section.data():
                uc.mem_write(section['sh_addr'], section.data())
        symbols = {s.name: s['st_value'] for s in parsed.get_section_by_name('.symtab').iter_symbols()}
    if 'test_stop' in symbols:
        stop = symbols['test_stop'] & ~1
        def on_stop(emulator, address, size, data):
            if address == stop:
                # Stop before the infinite loop, after marking completion here.
                emulator.mem_write(symbols['test_done'], struct.pack('<I', 1))
                emulator.emu_stop()
        uc.hook_add(UC_HOOK_CODE, on_stop, begin=stop, end=stop)
    uc.reg_write(UC_ARM_REG_SP, 0x2003fff0)
    uc.reg_write(UC_ARM_REG_LR, 0x100001)
    uc.emu_start(symbols['test_main'] | 1, 0x100000, count=5000000)
    def read(name):
        return struct.unpack('<I', uc.mem_read(symbols[name], 4))[0]
    checks, failed, done = read('test_checks'), read('test_failed_line'), read('test_done')
    print(f'{args.suite}: {checks} comprobaciones; primera linea fallida: {failed}; completo: {done}')
    if failed or not checks or not done:
        raise SystemExit(1)
