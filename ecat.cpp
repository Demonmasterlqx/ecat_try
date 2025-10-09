/*
 * This software is dual-licensed under GPLv3 and a commercial
 * license. See the file LICENSE.md distributed with this software for
 * full license information.
 */


#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <iostream>
#include <chrono>

#include "soem/soem.h"


OSAL_PACKED_BEGIN
typedef struct OSAL_PACKED
{
   struct
   {
      uint32 InputCounter[48];
   } inputs;
   struct
   {
      uint32 OutputCounter[48];
   } outputs;
   struct{
      uint8 email;
   } email;
} processdata_t;
OSAL_PACKED_END

static ecx_contextt ctx;

uint32 verify_network_configuration(ecx_contextt * ctx){
   // 输出 ctx->slavecount
   printf("Number of slaves found: %d\n", ctx->slavecount);
   for (int i = 0; i < ctx->slavecount; i++){
      // 输出名字
      std::cout << "Slave " << i << ": " << ctx->slavelist[i].name << std::endl;
   }
   return ctx->slavecount;
}

int main (){
   const char *iface = "enp2s0";
   if (ecx_init(&ctx, iface) <= 0){
      printf("No socket connection on %s\nExcecute as root\n", iface);
      return -1;
   }
   printf("ec_init on %s succeeded.\n", iface);
   if(ecx_config_init(&ctx) <=0){
      printf("No slaves found!\n");
      ecx_close(&ctx);
      return -1;
   }
   else{
      printf("%d slaves found and configured.\n", ctx.slavecount);
   }
   verify_network_configuration(&ctx);

   #define IOMAP_SIZE (192*2 + 1)*4
   uint8_t IOmap[IOMAP_SIZE] = {};

   memset(IOmap, 0, IOMAP_SIZE);

   int size = 0;

   std::cout<< int(ctx.overlappedMode) << std::endl;
   std::cout<< int(ctx.packedMode) << std::endl;


   if(!(size=ecx_config_map_group(&ctx, IOmap, 0))){
      printf("IOmap size error\n");
      ecx_close(&ctx);
      return -1;
   }

   if(size*4 > IOMAP_SIZE){
      printf("IOmap size bigger than buffer\n");
      std::cout << "IOmap size: " << size * 4 << " bytes" << std::endl;
      std::cout << "IOMAP_SIZE: " << IOMAP_SIZE << " bytes" << std::endl;
      ecx_close(&ctx);
      return -1;
   }

   std::cout<< "ctx.grouplist[0].Obytes " << int(ctx.grouplist[0].Obytes) << std::endl;
   std::cout<< "ctx.grouplist[0].Ibytes " << int(ctx.grouplist[0].Ibytes) << std::endl;
   std::cout<< "ctx.grouplist[0].mbxstatuslength " << int(ctx.grouplist[0].mbxstatuslength) << std::endl;
   std::cout<< "ctx.grouplist[0].outputsWKC " << int(ctx.grouplist[0].outputsWKC) << std::endl;
   std::cout<< "ctx.grouplist[0].inputsWKC " << int(ctx.grouplist[0].inputsWKC) << std::endl;


   std::cout << "IOmap size: " << size << std::endl;
   processdata_t *pd = (processdata_t *)IOmap;

   int expectedWKC = ctx.grouplist[0].outputsWKC * 2 + ctx.grouplist[0].inputsWKC;

   std::cout << "Expected WKC: " << expectedWKC << std::endl;


   ecx_configdc(&ctx);

   ecx_statecheck(&ctx, 0, EC_STATE_SAFE_OP, EC_TIMEOUTSTATE * 4);

   ecx_send_processdata(&ctx);
   ecx_receive_processdata(&ctx, EC_TIMEOUTRET);

   ctx.slavelist[0].state = EC_STATE_OPERATIONAL;
   ecx_writestate(&ctx, 0);

   int chk = 200;
   /* wait for all slaves to reach OP state */
   do{
      ecx_send_processdata(&ctx);
      ecx_receive_processdata(&ctx, EC_TIMEOUTRET);
      ecx_statecheck(&ctx, 0, EC_STATE_OPERATIONAL, 50000);
   } while (chk-- && (ctx.slavelist[0].state != EC_STATE_OPERATIONAL));
   if (ctx.slavelist[0].state != EC_STATE_OPERATIONAL)
   {
      printf("Not all slaves reached operational state.\n");
      ecx_close(&ctx);
      return -1;
   }

   // 计算每次循环的时间
   // ...existing code...

   uint32_t pre_send = 0;
   uint64_t total_count = 0;
   uint64_t error_count = 0;
   const uint64_t report_interval = 1000;

   for (;;)
   {
      pd->inputs.InputCounter[0] =  rand() % 1000;
      auto loop_start = std::chrono::high_resolution_clock::now();

      ecx_send_processdata_group(&ctx, 0);
      int wkc = ecx_receive_processdata_group(&ctx, 0, EC_TIMEOUTRET);

      auto loop_end = std::chrono::high_resolution_clock::now();
      auto duration = std::chrono::duration_cast<std::chrono::microseconds>(loop_end - loop_start).count();

      bool error = false;
      if(pd->outputs.OutputCounter[0] != pre_send){
         std::cout << "Missed a cycle! Outputs: " << pd->outputs.OutputCounter[0] << " | Inputs: " << pd->inputs.InputCounter[0] << std::endl;
         std::cout << "本次循环耗时: " << duration << " 微秒" << std::endl;
         error = true;
      }
      if (wkc != expectedWKC)
      {
         // 接收数据错误
         printf("Processdata cycle failed: %d\n", wkc);
         std::cout << "本次循环耗时: " << duration << " 微秒" << std::endl;
         error = true;
      }

      total_count++;
      if(error) error_count++;

      if(total_count % report_interval == 0){
         double error_rate = (double)error_count / (double)total_count * 100.0;
         std::cout << "已运行 " << total_count << " 次，错误 " << error_count << " 次，错误率 " << error_rate << "%" << std::endl;
         std::cout << "本次循环耗时: " << duration << " 微秒" << std::endl;
         // 防止超大数字溢出
         if(total_count > 1000000000){
            total_count = 0;
            error_count = 0;
            std::cout << "计数已重置，防止溢出" << std::endl;
         }
      }

      // 输出全部 pd
      // std::cout << "Inputs: ";
      // for (int i = 0; i < 192; i++) {
      //    std::cout << int(pd->inputs.InputCounter[i]) << " ";
      // }
      // std::cout << std::endl;
      // std::cout << "Outputs: ";
      // for (int i = 0; i < 192; i++) {
      //    std::cout << int(pd->outputs.OutputCounter[i]) << " ";
      // }
      // std::cout << std::endl;
      // std::cout<< "----------------------------" << std::endl;


      pre_send = pd->inputs.InputCounter[0];

      memset(IOmap, 0, IOMAP_SIZE);

      osal_usleep(1000);
   }

   return 0;
}