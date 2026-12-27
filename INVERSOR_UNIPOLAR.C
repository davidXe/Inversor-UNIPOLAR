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
unsigned int8 sine_index_1 = 0;
unsigned int8 sine_index_2 = 0;
int16 duty_X = DUTY_MINIMO;
int16 duty_Y = DUTY_MINIMO;
int16 duty_maximo_actual = DUTY_MINIMO;
int8 valor_adc = 0;
///////////////////////////////////////////////////////////////////////////////
// Convierte la lectura del ADC en el limite superior de la amplitud PWM.
int16 obtener_duty_maximo(int8 lectura_adc)
{
   return DUTY_MINIMO + ((int32)lectura_adc * (DUTY_MAXIMO - DUTY_MINIMO)) / 255;
}
// Ajusta cada muestra senoidal y limita el resultado al rango permitido.
int16 ajustar_duty_pwm(int16 muestra_senoidal, int16 duty_limite)
{
   if(muestra_senoidal > 255) muestra_senoidal = 255;
   if(duty_limite < DUTY_MINIMO) duty_limite = DUTY_MINIMO;
   if(duty_limite > DUTY_MAXIMO) duty_limite = DUTY_MAXIMO;

   return DUTY_MINIMO + ((int32)muestra_senoidal * (duty_limite - DUTY_MINIMO)) / 255;
}
///////////////////////////////////////////////////////////////////////////////
// INTERRUPCIONES
///////////////////////////////////////////////////////////////////////////////
// ALTA PRIORIDAD (20 kHz, cada 50 us): escribe valores de duty ya acotados.
#int_PWMTB HIGH
void PWMTB_isr()
{
   set_power_pwm0_duty(duty_X);
   set_power_pwm2_duty(duty_Y);
}
// BAJA PRIORIDAD (10.8 kHz): avanza la tabla y prepara el siguiente par de duty.
#int_TIMER0
void TIMER0_isr()
{
   duty_X = ajustar_duty_pwm(SINE_WAVE_1[++sine_index_1], duty_maximo_actual);
   if(sine_index_1 > 89) sine_index_1 = 0;

   duty_Y = ajustar_duty_pwm(SINE_WAVE_2[++sine_index_2], duty_maximo_actual);
   if(sine_index_2 > 89) sine_index_2 = 0;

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
      valor_adc = read_adc();
      disable_interrupts(int_TIMER0);
      duty_maximo_actual = obtener_duty_maximo(valor_adc);
      enable_interrupts(int_TIMER0);
      delay_ms(10);
   }
}
