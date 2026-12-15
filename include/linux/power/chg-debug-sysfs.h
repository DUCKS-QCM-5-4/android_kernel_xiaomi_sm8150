/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __LINUX_POWER_CHG_DEBUG_SYSFS_H
#define __LINUX_POWER_CHG_DEBUG_SYSFS_H

#include <linux/errno.h>
#include <linux/types.h>

enum chg_debug_node_id {
	/* SMB5 / JEITA / FG4 debug & test knobs */
	CHG_DBG_SMB5_DEBUG_MASK = 0,
	CHG_DBG_SMB5_DISABLE_THERMAL,
	CHG_DBG_SMB5_DISABLE_HW_JEITA_HARDLIMIT,
	CHG_DBG_JEITA_DISABLE,
	CHG_DBG_FG4_OVERRIDE_BATT_TEMP,

	/* USB-PD Fixed PDO & AICL override knobs */
	CHG_DBG_PD_VBUS_MAX_MV,
	CHG_DBG_PD_MAX_9V_MA,
	CHG_DBG_PD_MAX_12V_MA,
	CHG_DBG_PD_UNVERIFIED_FCC_MA,
	CHG_DBG_PD_9V_CONT_AICL_MV,

	/* QC3.0 & BQ2597x override knobs (replaces hardcoded/DTBO changes) */
	CHG_DBG_QC3_CLASS_A_FCC_MA,
	CHG_DBG_QC3_BUS_CURR_MAX_MA,
	CHG_DBG_QC3_VBUS_MAX_MV,
	CHG_DBG_QC3_IBUS_MINUS_DEV_MA,
	CHG_DBG_QC3_THERMAL_FCC_USE_PPS,
	CHG_DBG_BQ_QC_BUS_OVP_MV,
	CHG_DBG_BQ_QC_BUS_OCP_MA,

	CHG_DBG_NODE_MAX,
};

typedef int (*chg_debug_get_fn)(void *priv, int *val);
typedef int (*chg_debug_set_fn)(void *priv, int val);

#ifdef CONFIG_CHG_DEBUG_SYSFS
int chg_debug_sysfs_register(enum chg_debug_node_id id,
			     chg_debug_get_fn get_fn,
			     chg_debug_set_fn set_fn,
			     void *priv);
int chg_debug_sysfs_register_int(enum chg_debug_node_id id, int *val_ptr);
int chg_debug_sysfs_register_bool(enum chg_debug_node_id id, bool *val_ptr);
int chg_debug_sysfs_register_val(enum chg_debug_node_id id, int default_val);
int chg_debug_get_val(enum chg_debug_node_id id, int default_val);
void chg_debug_sysfs_unregister(enum chg_debug_node_id id);
#else
static inline int chg_debug_sysfs_register(enum chg_debug_node_id id,
					   chg_debug_get_fn get_fn,
					   chg_debug_set_fn set_fn,
					   void *priv)
{
	return -EINVAL;
}

static inline int chg_debug_sysfs_register_int(enum chg_debug_node_id id,
					       int *val_ptr)
{
	return -EINVAL;
}

static inline int chg_debug_sysfs_register_bool(enum chg_debug_node_id id,
						bool *val_ptr)
{
	return -EINVAL;
}

static inline int chg_debug_sysfs_register_val(enum chg_debug_node_id id,
					       int default_val)
{
	return -EINVAL;
}

static inline int chg_debug_get_val(enum chg_debug_node_id id, int default_val)
{
	return default_val;
}

static inline void chg_debug_sysfs_unregister(enum chg_debug_node_id id)
{
}
#endif

#endif /* __LINUX_POWER_CHG_DEBUG_SYSFS_H */
