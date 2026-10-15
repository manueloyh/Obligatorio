"""Helper real de main.c bajo Cortex-M3, con HSIRDY simulado; sin placa."""
from pathlib import Path
import argparse,struct,subprocess,sys,tempfile
parser=argparse.ArgumentParser()
parser.add_argument('--deps',type=Path)
args=parser.parse_args()
base=Path(__file__).resolve().parent
if args.deps: sys.path.insert(0,str(args.deps.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB,UC_HOOK_MEM_READ
from unicorn.arm_const import UC_ARM_REG_SP,UC_ARM_REG_LR,UC_CPU_ARM_CORTEX_M3
root=base.parents[1]
if (base/'test_hsi_start.c').exists(): source=base/'test_hsi_start.c'
else: raise SystemExit('Falta test_hsi_start.c')
cc=sorted(Path('C:/ST').glob('STM32CubeIDE_*/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*/tools/bin/arm-none-eabi-gcc.exe'))[-1]
with tempfile.TemporaryDirectory(prefix='hsi-arranque-') as temp:
    temp=Path(temp); ld=temp/'test.ld'; elf=temp/'test.elf'
    ld.write_text('SECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .ARM.exidx : { *(.ARM.exidx*) } . = 0x20000000; .data : { *(.data*) } .bss (NOLOAD) : { *(.bss*) *(COMMON) } }')
    incs=['Core/Src','Core/Inc','Drivers/STM32F1xx_HAL_Driver/Inc','Drivers/CMSIS/Include',
          'Drivers/CMSIS/Device/ST/STM32F1xx/Include','Proyecto/App/Inc',
          'Middlewares/Third_Party/FreeRTOS/Source/include','Middlewares/Third_Party/FreeRTOS/Source/CMSIS_RTOS',
          'Middlewares/Third_Party/FreeRTOS/Source/portable/GCC/ARM_CM3']
    cmd=[str(cc),'-mcpu=cortex-m3','-mthumb','-std=c11','-O0','-g','-Wall','-Wextra','-Werror',
         '-ffunction-sections','-fdata-sections','-nostdlib','-DUSE_HAL_DRIVER','-DSTM32F103xB',
         '-DOBLIGATORIO_NVIC_PRIO_BITS=3U','-Wl,--gc-sections,-e,test_main','-T'+str(ld)]
    cmd+=['-I'+str(root/i) for i in incs]
    cmd+=[str(source),'-lgcc','-o',str(elf)]
    subprocess.run(cmd,check=True)
    uc=Uc(UC_ARCH_ARM,UC_MODE_THUMB); uc.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M3)
    uc.mem_map(0x10000,0x100000); uc.mem_map(0x20000000,0x10000); uc.mem_map(0x40000000,0x30000)
    with elf.open('rb') as f:
        parsed=ELFFile(f)
        for s in parsed.iter_sections():
            if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS' and s.data(): uc.mem_write(s['sh_addr'],s.data())
        symbols={s.name:s['st_value'] for s in parsed.get_section_by_name('.symtab').iter_symbols()}
    def read(name): return struct.unpack('<I',uc.mem_read(symbols[name],4))[0]
    def ready(emulator,access,address,size,value,user):
        cr=struct.unpack('<I',emulator.mem_read(0x40021000,4))[0]
        if read('test_hsi_responde') and cr&1:
            emulator.mem_write(0x40021000,struct.pack('<I',cr|2))
    uc.hook_add(UC_HOOK_MEM_READ,ready,begin=0x40021000,end=0x40021003)
    uc.reg_write(UC_ARM_REG_SP,0x2000fff0); uc.reg_write(UC_ARM_REG_LR,0x100001)
    uc.emu_start(symbols['test_main']|1,0x100000,count=5000000)
    print('HSI:',read('test_checks'),'checks; fallo:',read('test_failed_line'),'completo:',read('test_done'))
    if read('test_failed_line') or not read('test_done'): raise SystemExit(1)
