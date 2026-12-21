#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/settings/settings.h>
#include <string.h>

#ifdef __cplusplus
extern "C"
{
#endif
#include <zboss_api.h>
#include <zcl/zb_zcl_on_off.h>
#include <zigbee/zigbee_error_handler.h>
#include <zb_nrf_platform.h>
#ifdef __cplusplus
}
#endif

#include "types.hpp"
#include "types_on_off.hpp"

LOG_MODULE_REGISTER(on_off, LOG_LEVEL_INF);

// ---------------------------------------------------------------
// Reglages a verifier sur le thermostat
// ---------------------------------------------------------------
#define APPUI_MS 400          // duree d'un appui
#define PAUSE_MS 600          // pause entre deux appuis
#define ECRAN_ALLUME_MS 5000  // l'ecran reste allume combien de temps apres un appui ?
#define POLL_MS 2000          // le module releve ses messages toutes les 2 s
#define REVEIL_AUTO 1         // 1 = reveil automatique de l'ecran ; 0 = 1 ON = 1 appui (reveil gere par le scenario)

namespace
{
    K_THREAD_STACK_DEFINE(pulse_stack, 1024);
    struct k_work_q pulse_q;
    bool pulse_q_started = false;
    int64_t last_press_ms = -100000; // commun aux 2 boutons (meme ecran)

#if DT_NODE_EXISTS(DT_ALIAS(led0))
    // LED du XIAO : s'allume pendant chaque appui (controle visuel)
    const struct gpio_dt_spec led_appui = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);
    bool led_ok = false;
#endif

    void appui(const struct gpio_dt_spec *pin)
    {
#if DT_NODE_EXISTS(DT_ALIAS(led0))
        if (led_ok) gpio_pin_set_dt(&led_appui, 1);
#endif
        gpio_pin_set_dt(pin, 1);
        k_msleep(APPUI_MS);
        gpio_pin_set_dt(pin, 0);
#if DT_NODE_EXISTS(DT_ALIAS(led0))
        if (led_ok) gpio_pin_set_dt(&led_appui, 0);
#endif
        last_press_ms = k_uptime_get();
    }

    // Reveil toutes les POLL_MS : a appliquer une fois Zigbee demarre
    // (un appel avant le demarrage est ignore). Reapplique toutes les minutes.
    // Version compilee : sert a effacer l'inclusion Zigbee apres chaque nouveau flash
    char build_memo[32];
    int build_load_cb(const char *key, size_t len, settings_read_cb read_cb, void *cb_arg, void *param)
    {
        ssize_t n = read_cb(cb_arg, build_memo, MIN(len, sizeof(build_memo) - 1));
        if (n >= 0)
        {
            build_memo[n] = 0;
        }
        return 0;
    }

    struct k_work_delayable poll_work;

    void set_poll(zb_uint8_t)
    {
        if (!ZB_JOINED())
        {
            return; // pas encore sur le reseau : on ne touche pas au reveil radio
        }
        zb_zdo_pim_set_long_poll_interval(POLL_MS);
        LOG_INF("Reveil radio regle : toutes les %d ms", POLL_MS);
    }

    void poll_work_handler(struct k_work *work)
    {
        zigbee_schedule_callback(set_poll, 0);
        k_work_schedule(&poll_work, K_SECONDS(60));
    }

    // Remet l'etat a OFF (execute dans le contexte de la pile Zigbee)
    void reset_attr(zb_uint8_t endpoint)
    {
        zb_uint8_t off = 0;
        zb_zcl_set_attr_val(endpoint, ZB_ZCL_CLUSTER_ID_ON_OFF, ZB_ZCL_CLUSTER_SERVER_ROLE,
                            ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID, &off, ZB_FALSE);
    }

    // Tourne dans sa propre file : les 2 boutons ne s'appuient jamais en meme temps
    void pulse_handler(struct k_work *work)
    {
        auto *pw = CONTAINER_OF(work, zbhome::components::PulseWork, work);

        LOG_INF("Debut des appuis (endpoint %d)", pw->endpoint);
        while (atomic_get(&pw->pending) > 0)
        {
            if (REVEIL_AUTO && k_uptime_get() - last_press_ms > ECRAN_ALLUME_MS)
            {
                appui(pw->pin); // 1er appui : reveille l'ecran seulement
                k_msleep(PAUSE_MS);
            }
            appui(pw->pin);     // appui utile : +/- 1 degre
            atomic_dec(&pw->pending);
            k_msleep(PAUSE_MS);
            LOG_INF("Appui fait (endpoint %d)", pw->endpoint);
        }

        zigbee_schedule_callback(reset_attr, pw->endpoint);
    }
}

namespace zbhome
{
    namespace components
    {
        bool OnOff::setup()
        {
            if (!pulse_q_started)
            {
                // Remise a zero du reseau : broche D3 (P0.29) reliee au GND au demarrage
                // -> le module oublie son ancienne inclusion et cherche un reseau ouvert.
                const struct device *gpio0 = DEVICE_DT_GET(DT_NODELABEL(gpio0));
                if (device_is_ready(gpio0) &&
                    gpio_pin_configure(gpio0, 29, GPIO_INPUT | GPIO_PULL_UP) == 0)
                {
                    k_msleep(10);
                    bool effacer = (gpio_pin_get_raw(gpio0, 29) == 0);

                    // Nouveau firmware flashe -> on repart d'une inclusion propre
                    const char *build = __DATE__ " " __TIME__;
                    build_memo[0] = 0;
                    settings_subsys_init();
                    settings_load_subtree_direct("aldes/build", build_load_cb, NULL);
                    if (strcmp(build_memo, build) != 0)
                    {
                        settings_save_one("aldes/build", build, strlen(build));
                        effacer = true;
                    }

                    if (effacer)
                    {
                        LOG_WRN("Nouveau firmware ou D3 au GND : effacement de l'inclusion Zigbee");
                        zb_set_nvram_erase_at_start(ZB_TRUE);
                    }
                    gpio_pin_configure(gpio0, 29, GPIO_DISCONNECTED);
                }
#if DT_NODE_EXISTS(DT_ALIAS(led0))
                led_ok = gpio_is_ready_dt(&led_appui) &&
                         gpio_pin_configure_dt(&led_appui, GPIO_OUTPUT_INACTIVE) == 0;
#endif
                k_work_queue_start(&pulse_q, pulse_stack, K_THREAD_STACK_SIZEOF(pulse_stack),
                                   K_PRIO_PREEMPT(10), NULL);
#if CONFIG_ZIGBEE_ROLE_END_DEVICE
                k_work_init_delayable(&poll_work, poll_work_handler);
                k_work_schedule(&poll_work, K_SECONDS(30));
#endif
                pulse_q_started = true;
            }

            gpio_pin_set_dt(&m_pin, 0); // optocoupleur au repos

            m_work.pin = &m_pin;
            m_work.endpoint = getEndpoint();
            atomic_set(&m_work.pending, 0);
            k_work_init(&m_work.work, pulse_handler);

            return zbhome::types::Component::setup();
        }

        void OnOff::zclSetAttrValue(zb_zcl_set_attr_value_param_t *setAttrValueParam)
        {
            LOG_INF("Commande recue : endpoint %d, cluster %d, attribut %d, valeur %d",
                    getEndpoint(), setAttrValueParam->cluster_id, setAttrValueParam->attr_id,
                    setAttrValueParam->values.data8);

            if (setAttrValueParam->cluster_id != ZB_ZCL_CLUSTER_ID_ON_OFF ||
                setAttrValueParam->attr_id != ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID)
            {
                return;
            }

            // Seul ON declenche un appui ; OFF est ignore
            if (!(bool)setAttrValueParam->values.data8)
            {
                return;
            }

            atomic_val_t avant = atomic_inc(&m_work.pending);
            k_work_submit_to_queue(&pulse_q, &m_work.work);
            LOG_INF("Appui(s) en attente : %d", (int)avant + 1);
        }
    }
}
