// SPDX-License-Identifier: GPL-2.0-only
/*
 * Unified charging debug & runtime override sysfs (/sys/kernel/chg_debug/)
 * Shared across QCOM (smb5, fg4, step-chg-jeita), TI (cp_qc30, bq2597x),
 * and USB-PD (policy_engine) drivers.
 */

#define pr_fmt(fmt) "chg_debug_sysfs: " fmt

#include <linux/kernel.h>
#include <linux/kobject.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/power/chg-debug-sysfs.h>
#include <linux/sysfs.h>

struct chg_debug_node {
	enum chg_debug_node_id id;
	struct kobj_attribute attr;
	chg_debug_get_fn get_fn;
	chg_debug_set_fn set_fn;
	void *priv;
	int stored_val;
	bool has_stored_val;
	bool registered;
};

static DEFINE_MUTEX(chg_debug_lock);
static struct kobject *chg_debug_kobj;

static const char * const chg_debug_node_names[CHG_DBG_NODE_MAX] = {
	[CHG_DBG_SMB5_DEBUG_MASK] = "smb5_debug_mask",
	[CHG_DBG_SMB5_DISABLE_THERMAL] = "smb5_disable_thermal",
	[CHG_DBG_SMB5_DISABLE_HW_JEITA_HARDLIMIT] = "smb5_disable_hw_jeita_hardlimit",
	[CHG_DBG_JEITA_DISABLE] = "jeita_disable",
	[CHG_DBG_FG4_OVERRIDE_BATT_TEMP] = "fg4_override_batt_temp",

	[CHG_DBG_PD_VBUS_MAX_MV] = "pd_vbus_max_mv",
	[CHG_DBG_PD_MAX_9V_MA] = "pd_max_9v_ma",
	[CHG_DBG_PD_MAX_12V_MA] = "pd_max_12v_ma",
	[CHG_DBG_PD_UNVERIFIED_FCC_MA] = "pd_unverified_fcc_ma",
	[CHG_DBG_PD_9V_CONT_AICL_MV] = "pd_9v_cont_aicl_mv",

	[CHG_DBG_QC3_CLASS_A_FCC_MA] = "qc3_class_a_fcc_ma",
	[CHG_DBG_QC3_BUS_CURR_MAX_MA] = "qc3_bus_curr_max_ma",
	[CHG_DBG_QC3_VBUS_MAX_MV] = "qc3_vbus_max_mv",
	[CHG_DBG_QC3_IBUS_MINUS_DEV_MA] = "qc3_ibus_minus_dev_ma",
	[CHG_DBG_QC3_THERMAL_FCC_USE_PPS] = "qc3_thermal_fcc_use_pps",
	[CHG_DBG_BQ_QC_BUS_OVP_MV] = "bq_qc_bus_ovp_mv",
	[CHG_DBG_BQ_QC_BUS_OCP_MA] = "bq_qc_bus_ocp_ma",
};

static struct chg_debug_node chg_debug_nodes[CHG_DBG_NODE_MAX];

static ssize_t chg_debug_show(struct kobject *kobj,
			      struct kobj_attribute *attr, char *buf)
{
	struct chg_debug_node *node =
		container_of(attr, struct chg_debug_node, attr);
	int val = 0, rc;

	if (!node->get_fn)
		return -EOPNOTSUPP;

	rc = node->get_fn(node->priv, &val);
	if (rc < 0)
		return rc;

	return scnprintf(buf, PAGE_SIZE, "%d\n", val);
}

static ssize_t chg_debug_store(struct kobject *kobj,
			       struct kobj_attribute *attr,
			       const char *buf, size_t count)
{
	struct chg_debug_node *node =
		container_of(attr, struct chg_debug_node, attr);
	int val = 0, rc;

	if (!node->set_fn)
		return -EOPNOTSUPP;

	rc = kstrtoint(buf, 0, &val);
	if (rc < 0)
		return rc;

	rc = node->set_fn(node->priv, val);
	if (rc < 0)
		return rc;

	return count;
}

static int chg_debug_int_get(void *priv, int *val)
{
	int *ptr = priv;

	*val = READ_ONCE(*ptr);
	return 0;
}

static int chg_debug_int_set(void *priv, int val)
{
	int *ptr = priv;

	WRITE_ONCE(*ptr, val);
	return 0;
}

static int chg_debug_bool_get(void *priv, int *val)
{
	bool *ptr = priv;

	*val = READ_ONCE(*ptr) ? 1 : 0;
	return 0;
}

static int chg_debug_bool_set(void *priv, int val)
{
	bool *ptr = priv;

	WRITE_ONCE(*ptr, !!val);
	return 0;
}

int chg_debug_sysfs_register(enum chg_debug_node_id id,
			     chg_debug_get_fn get_fn,
			     chg_debug_set_fn set_fn,
			     void *priv)
{
	struct chg_debug_node *node;
	int rc = 0;

	if (id < 0 || id >= CHG_DBG_NODE_MAX || !chg_debug_node_names[id])
		return -EINVAL;

	mutex_lock(&chg_debug_lock);

	if (!chg_debug_kobj) {
		chg_debug_kobj = kobject_create_and_add("chg_debug", kernel_kobj);
		if (!chg_debug_kobj) {
			rc = -ENOMEM;
			goto out;
		}
	}

	node = &chg_debug_nodes[id];
	if (node->registered) {
		node->get_fn = get_fn;
		node->set_fn = set_fn;
		node->priv = priv;
		goto out;
	}

	node->id = id;
	node->get_fn = get_fn;
	node->set_fn = set_fn;
	node->priv = priv;
	sysfs_attr_init(&node->attr.attr);
	node->attr.attr.name = chg_debug_node_names[id];
	node->attr.attr.mode = 0644;
	node->attr.show = chg_debug_show;
	node->attr.store = chg_debug_store;

	rc = sysfs_create_file(chg_debug_kobj, &node->attr.attr);
	if (rc < 0) {
		pr_err("Failed to create sysfs node %s rc=%d\n",
		       chg_debug_node_names[id], rc);
		goto out;
	}

	node->registered = true;
	pr_info("Registered /sys/kernel/chg_debug/%s\n",
		chg_debug_node_names[id]);

out:
	mutex_unlock(&chg_debug_lock);
	return rc;
}
EXPORT_SYMBOL_GPL(chg_debug_sysfs_register);

int chg_debug_sysfs_register_int(enum chg_debug_node_id id, int *val_ptr)
{
	if (!val_ptr)
		return -EINVAL;

	return chg_debug_sysfs_register(id, chg_debug_int_get,
					chg_debug_int_set, val_ptr);
}
EXPORT_SYMBOL_GPL(chg_debug_sysfs_register_int);

int chg_debug_sysfs_register_bool(enum chg_debug_node_id id, bool *val_ptr)
{
	if (!val_ptr)
		return -EINVAL;

	return chg_debug_sysfs_register(id, chg_debug_bool_get,
					chg_debug_bool_set, val_ptr);
}
EXPORT_SYMBOL_GPL(chg_debug_sysfs_register_bool);

int chg_debug_sysfs_register_val(enum chg_debug_node_id id, int default_val)
{
	struct chg_debug_node *node;

	if (id < 0 || id >= CHG_DBG_NODE_MAX)
		return -EINVAL;

	node = &chg_debug_nodes[id];
	if (!node->has_stored_val) {
		WRITE_ONCE(node->stored_val, default_val);
		node->has_stored_val = true;
	}

	return chg_debug_sysfs_register_int(id, &node->stored_val);
}
EXPORT_SYMBOL_GPL(chg_debug_sysfs_register_val);

int chg_debug_get_val(enum chg_debug_node_id id, int default_val)
{
	struct chg_debug_node *node;

	if (id < 0 || id >= CHG_DBG_NODE_MAX)
		return default_val;

	node = &chg_debug_nodes[id];
	if (!node->has_stored_val)
		return default_val;

	return READ_ONCE(node->stored_val);
}
EXPORT_SYMBOL_GPL(chg_debug_get_val);

void chg_debug_sysfs_unregister(enum chg_debug_node_id id)
{
	struct chg_debug_node *node;

	if (id < 0 || id >= CHG_DBG_NODE_MAX)
		return;

	mutex_lock(&chg_debug_lock);
	node = &chg_debug_nodes[id];
	if (node->registered && chg_debug_kobj) {
		sysfs_remove_file(chg_debug_kobj, &node->attr.attr);
		node->registered = false;
		node->get_fn = NULL;
		node->set_fn = NULL;
		node->priv = NULL;
	}
	mutex_unlock(&chg_debug_lock);
}
EXPORT_SYMBOL_GPL(chg_debug_sysfs_unregister);
