
#include <18F2431.h>
#device ADC=8
#device HIGH_INTS=TRUE          // Habilita las interrupciones de alta prioridad
#fuses HS
#fuses WDT
#fuses PROTECT
#fuses BROWNOUT
#fuses PUT
#fuses NOMCLR
#use delay(crystal=20MHz, restart_wdt)
///////////////////////////////////////////////////////////////////////////////
#define PERIOD            249
#define TIMER0_RELOAD     64818
#define SINE_PUNTOS       180
#define DUTY_MINIMO       100
#define DUTY_MAXIMO       990
///////////////////////////////////////////////////////////////////////////////
int const SINE_WAVE_1[91]=
{
   128,137,146,154,163,171,180,188,195,203,210,216,222,228,233,238,242,246,249,
   251,253,254,255,255,254,253,251,249,246,242,238,233,228,222,216,210,203,195,
   188,180,171,163,154,146,137,128,119,110,102,93,85,76,68,61,53,46,40,34,28,23,
   18,14,10,7,5,3,2,1,1,2,3,5,7,10,14,18,23,28,34,40,46,53,61,68,76,85,93,102,
   110,119,128
};
int const SINE_WAVE_2[91]=
{
   128,119,110,102,93,85,76,68,61,53,46,40,34,28,23,18,14,10,7,5,3,2,1,1,2,3,5,
   7,10,14,18,23,28,34,40,46,53,61,68,76,85,93,102,110,119,128,137,146,154,163,
   171,180,188,195,203,210,216,222,228,233,238,242,246,249,251,253,254,255,255,
   254,253,251,249,246,242,238,233,228,222,216,210,203,195,188,180,171,163,154,
   146,137,128
};
///////////////////////////////////////////////////////////////////////////////
// VARIABLES GLOBALES
///////////////////////////////////////////////////////////////////////////////
unsigned int8  sine_index_1 = 0;
unsigned int8  sine_index_2 = 0;
int16 duty_X; 
int16 duty_Y;
FLOAT adc1;
INT16 VALUE;
///////////////////////////////////////////////////////////////////////////////
// INTERRUPCIONES
///////////////////////////////////////////////////////////////////////////////
// ALTA PRIORIDAD (20 kHz, cada 50 us): sin multiplicaciones ni divisiones.
// Solo actualiza los dos registros de duty con valores ya acotados.
#int_PWMTB HIGH
void PWMTB_isr()
{
   set_power_pwm0_duty((int16)(duty_X*3));
   set_power_pwm2_duty((int16)(duty_Y*3));
}
// BAJA PRIORIDAD (10.8 kHz): avanza la tabla y prepara el siguiente par de duty.
#int_TIMER0
void TIMER0_isr()
{
   duty_X=SINE_WAVE_1[++sine_index_1];
   if(sine_index_1>89)sine_index_1=0;
   
   duty_Y=SINE_WAVE_2[++sine_index_2];
   if(sine_index_2>89)sine_index_2=0;
   
   clear_interrupt(int_TIMER0);
   set_TIMER0(TIMER0_RELOAD);
}
///////////////////////////////////////////////////////////////////////////////
void main()
{
   setup_wdt(WDT_4S);
   setup_adc(ADC_CLOCK_DIV_64);
   setup_adc_ports(ALL_ANALOG);
   setup_power_pwm(PWM_CLOCK_DIV_4|PWM_FREE_RUN,1,0,PERIOD,0,1,5);
   setup_power_pwm_pins(3,3,0);
   setup_power_pwm_faults(PWM_ENABLE_FLTA);
   setup_timer_0(T0_INTERNAL|T0_DIV_1);
   set_adc_channel(0);
   delay_ms(1);
   set_timer0(TIMER0_RELOAD);
   clear_interrupt(int_TIMER0);
   clear_interrupt(int_PWMTB);
   enable_interrupts(int_TIMER0);//baja prioridad
   enable_interrupts(int_PWMTB);//alta prioridad
   enable_interrupts(GLOBAL);
   while(TRUE)
   {
      if(FLTA==1)
      {
         setup_power_pwm_pins(0,0,0);
         disable_interrupts(GLOBAL);
      }
      VALUE=read_adc();
      delay_ms(10);
      ADC1=VALUE*4/1023.0;
      delay_ms(300);
   }
}
