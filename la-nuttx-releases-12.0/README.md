# nuttx
```
./tools/configure.sh -l la-virt:nsh64
```
./tools/configure.sh：这是 NuttX 官方提供的一个配置脚本。它的作用就像是一个“工程搭建机器人”，负责把你选好的蓝图，复制到工程的根目录下。
-l：这是告诉脚本：“我现在是在 Linux 系统（或者是 WSL、macOS 等类 Unix 系统）下编译”。脚本会据此生成适合 Linux 环境的 Makefile 路径格式。
la-virt：板子名称 (Board Name)。这直接定位到了 boards/loongarch/qemu-la/la-virt/ 这个目录。它告诉内核：“我们要适配的硬件主板，是基于 QEMU 虚拟出来的 LoongArch 机器”。nsh64：配置项 (Configuration Profile)。这告诉内核：“在 la-virt 这块板子上，我想要套用那个名叫 nsh64 的预设方案”。  
它顺着你给的名字，跑到了 boards/loongarch/qemu-la/la-virt/configs/nsh64/ 目录下。它把这个目录下的一个叫 defconfig（默认配置文件）的文件，直接复制到了你 NuttX 的根目录，并把它改名为 .config！
```
make
```
当make时，由顶层makefile过渡到tool/unix.mk,构建可执行文件nuttx，他将../apps下的.c和本目录的.c一并构建可执行文件nuttx，因此在创建新的tcb时并把apps下的nsh_main的pc传入，最后再执行上下文切换后直接跳转到了nsh_main中。

## 记录
### Flat模式
NuttX 就像是一个戴着 OS 面具的“大号单片机程序”：内核代码和应用代码（../apps）被同一个 Makefile 揉在一起，交给同一个链接器（Linker），最终编译出一个巨大无比的 nuttx 镜像。在这个世界里，nsh_main 只是一个普通的 C 语言函数地址，ertn 跳转过去时，大家都在同一个物理内存里，并且都拥有着最高特权（PLV0）。
```
make
qemu-system-loongarch64 -M virt -m 6G -cpu la464 -kernel ./nuttx -nographic -serial mon:stdio
```

### BuildKernel模式
需要将apps输出为一个镜像文件，然后在nuttx下挂载这个镜像文件
```
cd ./apps 
make
```
```
genromfs -f romfs.img -d bin/
xxd -i romfs.img > nsh_romfsimg.h
cp nsh_romfsimg.h ~/Desktop/la-nuttx-releases-12.0/boards/loongarch/qemu-la/la-virt/src/
```
在la-nuttx-releases-12.0中./boards/loongarch/qemu-la/la-virt/src/qemu_la_appinit.c中包含该镜像并重写board_late_initialize：
```
void board_late_initialize(void)
{
  int ret;
  syslog(LOG_INFO, ">>> entery board_late_initialize!!! \n");

  /* 1. 注册内存磁盘：扇区大小通常设为 64 字节，那么扇区数量就是 总字节数 / 64 */
  ret = romdisk_register(0, (FAR const uint8_t *)romfs_img, romfs_img_len / 64, 64);
  syslog(LOG_INFO, ">>> romdisk_register ret = %d \n", ret);

  if (ret >= 0)
    {
      /* 2. 挂载文件系统：把 /dev/ram0 挂载到 /bin */
      ret = nx_mount("/dev/ram0", "/bin", "romfs", MS_RDONLY, NULL);
      syslog(LOG_INFO, ">>> nx_mount ret = %d \n", ret);
    }

  syslog(LOG_INFO, ">>> quit board_late_initialize!!! \n");
}
```  
为防止l1vaddr=0，也就是没有找到对应的地址，调整页池范围：
```
CONFIG_ARCH_PGPOOL_MAPPING=y
CONFIG_ARCH_PGPOOL_PBASE=0x90000000
CONFIG_ARCH_PGPOOL_VBASE=0x90000000
CONFIG_ARCH_PGPOOL_SIZE=134217728 //128mb
```
