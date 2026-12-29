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
// 60 Hz de salida con 90 muestras por ciclo:
// 5 MHz (Fosc/4) / (65536-64610) = ~5400 Hz de Timer0; 5400/90 ~= 60 Hz
#define TIMER0_RELOAD     64610
#define SINE_PUNTOS       90
#define DUTY_MINIMO       100
#define DUTY_MAXIMO       990
#define RAMPA_PASO        5      // paso de la rampa inicial de duty cada 10 ms (100->990 en ~1.8 s)
///////////////////////////////////////////////////////////////////////////////
int const SINE_WAVE_1[91]=
{
   0x80, 0x89, 0x92, 0x9A, 0xA3, 0xAB, 0xB4, 0xBC, 0xC3, 0xCB, 0xD2, 0xD8, 0xDE, 0xE4, 0xE9,
   0xEE, 0xF2, 0xF6, 0xF9, 0xFB, 0xFD, 0xFE, 0xFF, 0xFF, 0xFE, 0xFD, 0xFB, 0xF9, 0xF6, 0xF2,
   0xEE, 0xE9, 0xE4, 0xDE, 0xD8, 0xD2, 0xCB, 0xC3, 0xBC, 0xB4, 0xAB, 0xA3, 0x9A, 0x92, 0x89,
   0x80, 0x77, 0x6E, 0x66, 0x5D, 0x55, 0x4C, 0x44, 0x3D, 0x35, 0x2E, 0x28, 0x22, 0x1C, 0x17,
   0x12, 0xE, 0xA, 0x7, 0x5, 0x3, 0x2, 0x1, 0x1, 0x2, 0x3, 0x5, 0x7, 0xA, 0xE,
   0x12, 0x17, 0x1C, 0x22, 0x28, 0x2E, 0x35, 0x3D, 0x44, 0x4C, 0x55, 0x5D, 0x66, 0x6E, 0x77,
   0x80
};
int const SINE_WAVE_2[91]=
{
   0x80, 0x77, 0x6E, 0x66, 0x5D, 0x55, 0x4C, 0x44, 0x3D, 0x35, 0x2E, 0x28, 0x22, 0x1C, 0x17,
   0x12, 0xE, 0xA, 0x7, 0x5, 0x3, 0x2, 0x1, 0x1, 0x2, 0x3, 0x5, 0x7, 0xA, 0xE,
   0x12, 0x17, 0x1C, 0x22, 0x28, 0x2E, 0x35, 0x3D, 0x44, 0x4C, 0x55, 0x5D, 0x66, 0x6E, 0x77,
   0x80, 0x89, 0x92, 0x9A, 0xA3, 0xAB, 0xB4, 0xBC, 0xC3, 0xCB, 0xD2, 0xD8, 0xDE, 0xE4, 0xE9,
   0xEE, 0xF2, 0xF6, 0xF9, 0xFB, 0xFD, 0xFE, 0xFF, 0xFF, 0xFE, 0xFD, 0xFB, 0xF9, 0xF6, 0xF2,
   0xEE, 0xE9, 0xE4, 0xDE, 0xD8, 0xD2, 0xCB, 0xC3, 0xBC, 0xB4, 0xAB, 0xA3, 0x9A, 0x92, 0x89,
   0x80
};
///////////////////////////////////////////////////////////////////////////////
// VARIABLES GLOBALES
///////////////////////////////////////////////////////////////////////////////
unsigned int8 sine_index_1 = 0;
unsigned int8 sine_index_2 = 0;
int16 duty_X = DUTY_MINIMO;
int16 duty_Y = DUTY_MINIMO;
int16 duty_maximo_actual = DUTY_MINIMO;
int16 duty_objetivo = DUTY_MINIMO;
unsigned int8 rampa_inicial = 1;   // 1 = rampa de arranque activa; 0 = sigue al ADC directo
unsigned int8 valor_adc = 0;
///////////////////////////////////////////////////////////////////////////////
// Convierte la lectura del ADC (0..255) en el limite superior de la amplitud PWM.
// Se usa aritmetica de 8/16 bits (sin divisiones de 32 bits) para que no
// deshabilite interrupciones ni retrase el lazo de control.
int16 obtener_duty_maximo(unsigned int8 lectura_adc)
{
   unsigned int16 rango;
   unsigned int16 rango_escala;
   unsigned int16 prod_bajo;
   unsigned int16 desplazamiento;

   rango = DUTY_MAXIMO - DUTY_MINIMO;
   rango_escala = rango + (rango >> 8);   // aproxima rango * 256 / 255
   prod_bajo = (unsigned int16)(rango_escala & 0xFF) * lectura_adc;
   desplazamiento = (prod_bajo >> 8) +
                    (unsigned int16)(rango_escala >> 8) * lectura_adc;

   return DUTY_MINIMO + (int16)desplazamiento;
}
// Ajusta cada muestra senoidal y limita el resultado al rango permitido.
int16 ajustar_duty_pwm(int16 muestra_senoidal, int16 duty_limite)
{
   unsigned int8 muestra;
   unsigned int16 rango;
   unsigned int16 rango_escala;
   unsigned int16 prod_bajo;
   unsigned int16 desplazamiento;

   if(muestra_senoidal < 0) muestra_senoidal = 0;
   if(muestra_senoidal > 255) muestra_senoidal = 255;
   if(duty_limite < DUTY_MINIMO) duty_limite = DUTY_MINIMO;
   if(duty_limite > DUTY_MAXIMO) duty_limite = DUTY_MAXIMO;

   muestra = (unsigned int8)muestra_senoidal;
   rango = (unsigned int16)(duty_limite - DUTY_MINIMO);
   rango_escala = rango + (rango >> 8);   // aproxima rango * 256 / 255
   prod_bajo = (unsigned int16)(rango_escala & 0xFF) * muestra;
   desplazamiento = (prod_bajo >> 8) +
                    (unsigned int16)(rango_escala >> 8) * muestra;

   return DUTY_MINIMO + (int16)desplazamiento;
}
// Rampa ascendente de arranque: avanza un paso (RAMPA_PASO) desde DUTY_MINIMO
// hasta el nivel fijado por el ADC, sin sobrepasarlo. Solo se usa al inicio.
int16 avanzar_rampa_duty(int16 duty_actual, int16 objetivo)
{
   if(objetivo < DUTY_MINIMO) objetivo = DUTY_MINIMO;
   if(objetivo > DUTY_MAXIMO) objetivo = DUTY_MAXIMO;

   if(duty_actual < objetivo)
   {
      duty_actual += RAMPA_PASO;
      if(duty_actual > objetivo) duty_actual = objetivo;
   }
   else
   {
      duty_actual = objetivo;
   }

   return duty_actual;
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
// BAJA PRIORIDAD (4.5 kHz): avanza la tabla y prepara el siguiente par de duty.
#int_TIMER0
void TIMER0_isr()
{
   int16 nuevo_duty_X;
   int16 nuevo_duty_Y;
   int16 limite;

   clear_interrupt(int_TIMER0);
   set_timer0(TIMER0_RELOAD);   // recarga al inicio para no alargar el periodo

   limite = duty_maximo_actual;

   nuevo_duty_X = ajustar_duty_pwm(SINE_WAVE_1[++sine_index_1], limite);
   if(sine_index_1 >= SINE_PUNTOS) sine_index_1 = 0;

   nuevo_duty_Y = ajustar_duty_pwm(SINE_WAVE_2[++sine_index_2], limite);
   if(sine_index_2 >= SINE_PUNTOS) sine_index_2 = 0;

   // PWMTB (alta prioridad) no debe leer duty_X/duty_Y a medio actualizar.
   disable_interrupts(int_PWMTB);
   duty_X = nuevo_duty_X;
   duty_Y = nuevo_duty_Y;
   enable_interrupts(int_PWMTB);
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
      // Protege el calculo y la actualizacion del limite frente a TIMER0
      disable_interrupts(int_TIMER0);
      duty_objetivo = obtener_duty_maximo(valor_adc);
      if(rampa_inicial)
      {
         duty_maximo_actual = avanzar_rampa_duty(duty_maximo_actual, duty_objetivo);
         if(duty_maximo_actual == duty_objetivo)
            rampa_inicial = 0;   // termino la rampa: ahora sigue directo al ADC
      }
      else
      {
         duty_maximo_actual = duty_objetivo;
      }
      enable_interrupts(int_TIMER0);
      delay_ms(10);
   }
}
