/*********************************************************************************************************************
 * Project : Astro Envlight
 * Author  : PEB <pebdev@lavache.com> 
 * Date    : 2024.12.01
 *********************************************************************************************************************
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 * 
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *********************************************************************************************************************/


/** I N C L U D E S **************************************************************************************************/
#include <Arduino.h>
#include <avr/sleep.h>
#include <avr/wdt.h>
#include <NewPing.h>
#include <CircularBuffer.hpp>


/** D E F I N E S ****************************************************************************************************/
// SW info
#define SW_NAME                             "Astro Envlight"
#define SW_VERSION                          "v1.0.0"

// Features
#define FEAT_ENABLE_UART                    // Comment to disable
//#define FEAT_UART_RAW                       // Comment to disable
#define FEAT_UART_GRAPH                     // Comment to disable
//#define FEAT_ENABLE_LOW_POWER             // Comment to disable

// GPIO
#define GPIO_US_TRIG_1                      (5)
#define GPIO_US_ECHO_1                      (4)
#define GPIO_US_TRIG_2                      (7)
#define GPIO_US_ECHO_2                      (6)
#define GPIO_US_TRIG_3                      (3)
#define GPIO_US_ECHO_3                      (2)
#define GPIO_LED_CTRL                       (A4)
#define GPIO_LED_ALIVE                      (A5)
#define GPIO_BUZZER                         (8)

// Configuration
#define CONFIG_US_NUMBER_SENSORS            (3)
#define CONFIG_US_DETECTION_THRESHOLD_CM    (10)
#define CONFIG_US_NB_CONFIRMATION           (3)
#define CONFIG_US_NB_AVERAGE                (30)
#define CONFIG_US_DELAY_COOLDOWN_MS         (100)
#define CONFIG_SYSTEM_SLEEP_TIME_MS         (1000)
#define CONFIG_LED_ON_DURATION_MS           (5000)
#define CONFIG_LED_ALIVE_INTERVAL_MS        (15000)

// US
#define US_DISTANCE_MAX                     (400)


/** D E C L A R A T I O N S ******************************************************************************************/
// Led spot
uint32_t led_spot_off_time_ms = 0;

// Led alive
bool led_alive_on_state = false;
uint32_t last_led_alive_toggle_time = 0;
uint32_t last_led_alive_check_time = 0;

// US
int32_t us_confirmation_counter[CONFIG_US_NUMBER_SENSORS] = {0};
int32_t us_ref_distance_cm[CONFIG_US_NUMBER_SENSORS] = {0};
CircularBuffer<int32_t, CONFIG_US_NB_AVERAGE> us_buffer_distance_cm[CONFIG_US_NUMBER_SENSORS];
NewPing sonarList[CONFIG_US_NUMBER_SENSORS] = {
  NewPing(GPIO_US_TRIG_1, GPIO_US_ECHO_1, US_DISTANCE_MAX),
  NewPing(GPIO_US_TRIG_2, GPIO_US_ECHO_2, US_DISTANCE_MAX), 
  NewPing(GPIO_US_TRIG_3, GPIO_US_ECHO_3, US_DISTANCE_MAX)
};


/** M A I N  F U N C T I O N S ***************************************************************************************/
void setup (void)
{
  // Debug connection
  #ifdef FEAT_ENABLE_UART
    Serial.begin(115200);
  #endif

  // Pinout configuration
  pinMode(GPIO_US_TRIG_1, OUTPUT);
  pinMode(GPIO_US_ECHO_1, INPUT);
  pinMode(GPIO_US_TRIG_2, OUTPUT);
  pinMode(GPIO_US_ECHO_2, INPUT);
  pinMode(GPIO_US_TRIG_3, OUTPUT);
  pinMode(GPIO_US_ECHO_3, INPUT);
  pinMode(GPIO_LED_CTRL,  OUTPUT);
  pinMode(GPIO_LED_ALIVE, OUTPUT);
  pinMode(GPIO_BUZZER,    OUTPUT);

  digitalWrite(GPIO_US_TRIG_1,  LOW);
  digitalWrite(GPIO_US_TRIG_2,  LOW);
  digitalWrite(GPIO_US_TRIG_3,  LOW);
  digitalWrite(GPIO_LED_CTRL,   LOW);
  digitalWrite(GPIO_LED_ALIVE,  LOW);
  digitalWrite(GPIO_BUZZER,     LOW);

  // Set the watchdog for low power mode
  #ifdef FEAT_ENABLE_LOW_POWER
    lowpower_setup(CONFIG_SYSTEM_SLEEP_TIME_MS);
  #endif

  #ifdef FEAT_UART_RAW
    Serial.println("-------------------------------------------------");
    Serial.print(SW_NAME);
    Serial.print(" - ");
    Serial.println(SW_VERSION);
  #endif
}

/*-------------------------------------------------------------------------------------------------------------------*/
void loop (void)
{
  // Check all sensors status
  for (int8_t i=0; i<CONFIG_US_NUMBER_SENSORS; i++)
  {
    // Measure US distance (median value)
    int32_t us_distance_cm = us_get_measure_distance_cm(i);

    // Add value to the average buffer
    if (us_distance_cm != 0)
      us_buffer_distance_cm[i].push(us_distance_cm);

    // Motion is detected, turns on leds
    if (us_is_detection(i) == true)
      led_spot_on(true);
  }

  // Debug
  #ifdef FEAT_UART_GRAPH
    for (int8_t i=0; i<CONFIG_US_NUMBER_SENSORS; i++)
    {
      Serial.print("REF");
      Serial.print(i);
      Serial.print(":");
      Serial.print(us_ref_distance_cm[i]);
      Serial.print(",");

      Serial.print("AVG");
      Serial.print(i);
      Serial.print(":");
      Serial.print(utils_calculate_average(i));
      Serial.print(",");

      Serial.print("CONF");
      Serial.print(i);
      Serial.print(":");
      Serial.print(us_confirmation_counter[i]);
      Serial.print(",");
    }
    Serial.println();
  #endif

  #ifdef FEAT_UART_RAW
    /*
    for (int8_t i=0; i<CONFIG_US_NUMBER_SENSORS; i++)
    {
      Serial.print(us_distance_cm[i]);
      Serial.print("cm | ");
    }
    Serial.println();
    */
  #endif

  // Update the led alive status
  led_spot_update();
  led_alive_update();

  // Enter in sleep mode
  #ifdef FEAT_ENABLE_LOW_POWER
    lowpower_update();
  #endif

  delay (10);
}


/*********************************************************************************************************************/
/**** US FUNCTIONS ***************************************************************************************************/

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Measure the distance with an US sensor in cm.
// @return distance in cm.
/*-------------------------------------------------------------------------------------------------------------------*/
int32_t us_get_measure_distance_cm (uint8_t _id)
{
  int32_t retval = sonarList[_id].ping_cm();
  
  // Wait 50ms between pings (about 20 pings/sec). 29ms should be the shortest delay between pings.
  delay(CONFIG_US_DELAY_COOLDOWN_MS);
  return retval;
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Allow user to know if a US detect a presence or not.
// @param _sensor_index : index of the sensor.
// @return true if a us detect a presence, otherwise false.
/*-------------------------------------------------------------------------------------------------------------------*/
bool us_is_detection (int8_t _sensor_index)
{
  bool retval = false;
  int32_t _distance_cm      = us_buffer_distance_cm[_sensor_index].last();
  int32_t _avg_distance_cm  = utils_calculate_average(_sensor_index);

  // First call, we set the reference distance
  if (us_ref_distance_cm[_sensor_index] == 0)
    us_ref_distance_cm[_sensor_index] = _distance_cm;

  // We have a detection
  if ((abs(us_ref_distance_cm[_sensor_index]-_avg_distance_cm) > CONFIG_US_DETECTION_THRESHOLD_CM) && (us_ref_distance_cm != 0))
  {
    // Need confirmation
    if (us_confirmation_counter[_sensor_index] < CONFIG_US_NB_CONFIRMATION)
    {
      #ifdef FEAT_UART_RAW
        Serial.print(" US");
        Serial.print(_sensor_index);
        Serial.print(" confirmation ");
        Serial.print(us_confirmation_counter[_sensor_index]+1);
        Serial.print(" / ");
        Serial.println(CONFIG_US_NB_CONFIRMATION);
      #endif

      us_confirmation_counter[_sensor_index]  = us_confirmation_counter[_sensor_index]+1;
    }

    // Detection confirmed
    else
    {
      #ifdef FEAT_UART_RAW
        Serial.print("US");
        Serial.print(_sensor_index);
        Serial.print(" detection : prev= ");
        Serial.print(_distance_cm);
        Serial.print(" | curr=");
        Serial.print(_distance_cm);
        Serial.print(" | diff=");
        Serial.println(abs(_distance_cm-_avg_distance_cm));
      #endif

      retval = true;
      us_confirmation_counter[_sensor_index]  = 0;
      us_ref_distance_cm[_sensor_index] = _avg_distance_cm;

      for (int16_t i=0; i<50; i++)
      {
        digitalWrite(GPIO_BUZZER, LOW);
        delayMicroseconds(100);
        digitalWrite(GPIO_BUZZER, HIGH);
        delayMicroseconds(100);
      }
    }
  }

  // No detection
  else
  {
    us_confirmation_counter[_sensor_index]  = 0;
  }
  
  return retval;
}


/*********************************************************************************************************************/
/**** TOOLS **********************************************************************************************************/

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Calculate average of a us buffer.
// @param _sensor_id : id of the us sensor.
// @return average value.
/*-------------------------------------------------------------------------------------------------------------------*/
int32_t utils_calculate_average (int8_t _sensor_id)
{
    int32_t sum = 0;
    for (int16_t i=0; i<us_buffer_distance_cm[_sensor_id].size(); i++)
    {
      sum += us_buffer_distance_cm[_sensor_id][i];
    }
    return (sum/us_buffer_distance_cm[_sensor_id].size());
}


/*********************************************************************************************************************/
/**** LEDS FUNCTIONS *************************************************************************************************/

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Switch on/off led alive.
// @param _state : true| false.
/*-------------------------------------------------------------------------------------------------------------------*/
void led_spot_on (bool _state)
{
  if (_state == true)
  {
    digitalWrite(GPIO_LED_CTRL, HIGH);
    led_spot_off_time_ms = millis() + CONFIG_LED_ON_DURATION_MS;
  }
  else
  {
    digitalWrite(GPIO_LED_CTRL, LOW);
    led_spot_off_time_ms = 0;
  }
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Return the status of the led spot.
// @return true | false.
/*-------------------------------------------------------------------------------------------------------------------*/
bool led_spot_is_on (void)
{
  if (led_spot_off_time_ms > 0)
    return true;
  
  return false;
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Update the alive led state.
/*-------------------------------------------------------------------------------------------------------------------*/
void led_spot_update (void)
{
  // Turns off led if the time was reached
  if (millis() > led_spot_off_time_ms)
  {
    led_spot_on(false);
  }
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Update the alive led state.
/*-------------------------------------------------------------------------------------------------------------------*/
void led_alive_update (void)
{
  uint32_t current_time = millis();

  // Switch on the alive led
  if (current_time - last_led_alive_check_time >= CONFIG_LED_ALIVE_INTERVAL_MS)
  {
    led_alive_on_state = true;
    last_led_alive_toggle_time = current_time;
    last_led_alive_check_time = current_time;
    digitalWrite(GPIO_LED_ALIVE, HIGH);
  }

  // Switch off the alive led
  if (led_alive_on_state && (current_time - last_led_alive_toggle_time >= 100))
  {
    led_alive_on_state = false;
    digitalWrite(GPIO_LED_ALIVE, LOW);
  }
}


/*********************************************************************************************************************/
/**** LOW POWER MODE *************************************************************************************************/

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Watchdog interrupt.
/*-------------------------------------------------------------------------------------------------------------------*/
ISR (WDT_vect)
{
  // Nothing todo
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Set watchdog configuration used to switch the arduino in sleep mode to save power.
// @param _interval_ms : time of the arduino sleep.
/*-------------------------------------------------------------------------------------------------------------------*/
void lowpower_setup (int16_t _interval_ms)
{
  wdt_reset();                        // Reset watchdog state
  MCUSR &= ~(1 << WDRF);              // Erase the WDT flag
  WDTCSR = (1 << WDCE) | (1 << WDE);  // Enable update of WDT registers

  // Set the WDT delay
  if (_interval_ms <= 16) {
    WDTCSR = (1 << WDIE);
  } else if (_interval_ms <= 32) {
    WDTCSR = (1 << WDIE) | (1 << WDP0);
  } else if (_interval_ms <= 64) {
    WDTCSR = (1 << WDIE) | (1 << WDP1);
  } else if (_interval_ms <= 125) {
    WDTCSR = (1 << WDIE) | (1 << WDP1) | (1 << WDP0);
  } else if (_interval_ms <= 250) {
    WDTCSR = (1 << WDIE) | (1 << WDP2);
  } else if (_interval_ms <= 500) {
    WDTCSR = (1 << WDIE) | (1 << WDP2) | (1 << WDP0);
  } else if (_interval_ms <= 1000) {
    WDTCSR = (1 << WDIE) | (1 << WDP2) | (1 << WDP1);
  } else if (_interval_ms <= 2000) {
    WDTCSR = (1 << WDIE) | (1 << WDP2) | (1 << WDP1) | (1 << WDP0);
  } else if (_interval_ms <= 4000) {
    WDTCSR = (1 << WDIE) | (1 << WDP3);
  } else {
    WDTCSR = (1 << WDIE) | (1 << WDP3) | (1 << WDP0);
  }
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Enter in sleep mode to save energy.
/*-------------------------------------------------------------------------------------------------------------------*/
void lowpower_enter_sleep_mode (void)
{
  digitalWrite(GPIO_LED_ALIVE, LOW);

  #ifdef FEAT_UART_RAW
    Serial.println("SLEEP IN...");
    delay(100);
  #endif

  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();
  sleep_mode();

  // Display message after the wake up
  digitalWrite(GPIO_LED_ALIVE, HIGH);

  #ifdef FEAT_UART_RAW
    Serial.println("SLEEP OUT...");
    delay(100);
  #endif
}

/*-------------------------------------------------------------------------------------------------------------------*/
// @brief [PUBLIC] Update lowpower state.
/*-------------------------------------------------------------------------------------------------------------------*/
void lowpower_update (void)
{
  if (led_spot_is_on() == true)
    wdt_reset();
  else
    lowpower_enter_sleep_mode();
}
