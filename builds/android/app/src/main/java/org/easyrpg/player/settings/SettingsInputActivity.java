package org.easyrpg.player.settings;

import android.content.Intent;
import android.os.Bundle;
import android.view.View;
import android.widget.AdapterView;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ImageButton;
import android.widget.SeekBar;
import android.widget.TextView;

import androidx.appcompat.widget.AppCompatSpinner;

import org.easyrpg.player.BaseActivity;
import org.easyrpg.player.R;
import org.easyrpg.player.button_mapping.ButtonMappingActivity;
import org.easyrpg.player.button_mapping.InputLayout;

import java.util.Locale;

public class SettingsInputActivity extends BaseActivity implements View.OnClickListener {
    private CheckBox enableVibrateWhenSlidingCheckbox;
    private SeekBar layoutTransparencyLayout, layoutSizeSeekBar;
    private EditText fastForwardMultiplierEditText;
    private TextView layoutTransparencyTextView, layoutSizeTextView, fastForwardMultiplierTextView;
    private float lastValidFastForwardMultiplier;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        this.setContentView(R.layout.activity_settings_inputs);

        // Setting UI components
        CheckBox enableVibrationCheckBox = findViewById(R.id.settings_enable_vibration);
        enableVibrationCheckBox.setChecked(SettingsManager.isVibrationEnabled());
        enableVibrationCheckBox.setOnClickListener(this);

        enableVibrateWhenSlidingCheckbox = findViewById(R.id.settings_vibrate_when_sliding);
        enableVibrateWhenSlidingCheckbox.setChecked(SettingsManager.isVibrateWhenSlidingDirectionEnabled());
        enableVibrateWhenSlidingCheckbox.setOnClickListener(this);

        CheckBox showABasZXcheckbox = findViewById(R.id.settings_show_ab_as_zx);
        showABasZXcheckbox.setChecked(SettingsManager.getShowABasZX());
        showABasZXcheckbox.setOnClickListener(this);

        configureFastForwardButton();
        configureLayoutTransparencySystem();
        configureLayoutSizeSystem();

        ImageButton horizontalLayoutSettingsButton = findViewById(R.id.settings_horizontal_input_layout_settings_button);
        horizontalLayoutSettingsButton.setOnClickListener(view -> editInputLayout(InputLayout.Orientation.ORIENTATION_HORIZONTAL));

        ImageButton verticalLayoutSettingsButton = findViewById(R.id.settings_vertical_input_layout_settings_button);
        verticalLayoutSettingsButton.setOnClickListener(view -> editInputLayout(InputLayout.Orientation.ORIENTATION_VERTICAL));
    }

    @Override
    public void onClick(View v) {
        int id = v.getId();
        if (id == R.id.settings_enable_vibration) {
            CheckBox c = (CheckBox) v;
            SettingsManager.setVibrationEnabled(c.isChecked());
            enableVibrateWhenSlidingCheckbox.setEnabled(c.isChecked());
        } else if (id == R.id.settings_vibrate_when_sliding){
            SettingsManager.setVibrateWhenSlidingDirectionEnabled(((CheckBox) v).isChecked());
        } else if (id == R.id.settings_show_ab_as_zx) {
            SettingsManager.setShowABasZX(((CheckBox)v).isChecked());
        }
    }

    private void configureFastForwardButton() {
        AppCompatSpinner chooseFastForwardModeSpinner = findViewById(R.id.settings_fast_forward_mode);
        chooseFastForwardModeSpinner.setSelection(SettingsManager.getFastForwardMode());
        chooseFastForwardModeSpinner.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {

            @Override
            public void onItemSelected(AdapterView<?> adapterView, View view, int i, long l) {
                SettingsManager.setFastForwardMode(i);
            }

            @Override
            public void onNothingSelected(AdapterView<?> adapterView) {
            }
        });

        fastForwardMultiplierEditText = findViewById(R.id.settings_fast_forward_multiplier);
        lastValidFastForwardMultiplier = SettingsManager.getSpeedModifierA();
        fastForwardMultiplierEditText.setText(formatFastForwardMultiplier(lastValidFastForwardMultiplier));
        fastForwardMultiplierEditText.setOnEditorActionListener((view, actionId, event) -> {
            commitFastForwardMultiplier();
            return true;
        });
        fastForwardMultiplierEditText.setOnFocusChangeListener((view, hasFocus) -> {
            if (!hasFocus) {
                commitFastForwardMultiplier();
            }
        });

        fastForwardMultiplierTextView = findViewById(R.id.settings_fast_forward_multiplier_text_view);
        fastForwardMultiplierTextView.setText(R.string.fast_forward_factor);
    }

    private String formatFastForwardMultiplier(float value) {
        return String.format(Locale.US, "%.1f", value);
    }

    private void commitFastForwardMultiplier() {
        if (fastForwardMultiplierEditText == null) {
            return;
        }

        String text = fastForwardMultiplierEditText.getText().toString().trim().replace(',', '.');
        final float value;
        try {
            value = Float.parseFloat(text);
        } catch (NumberFormatException e) {
            fastForwardMultiplierEditText.setText(formatFastForwardMultiplier(lastValidFastForwardMultiplier));
            return;
        }

        if (Float.isNaN(value) || Float.isInfinite(value)) {
            fastForwardMultiplierEditText.setText(formatFastForwardMultiplier(lastValidFastForwardMultiplier));
            return;
        }

        float clamped = Math.max(0.1f, Math.min(100.0f, value));
        clamped = Math.round(clamped * 10.0f) / 10.0f;
        SettingsManager.setSpeedModifierA(clamped);
        lastValidFastForwardMultiplier = clamped;
        fastForwardMultiplierEditText.setText(formatFastForwardMultiplier(clamped));
    }

    @Override
    protected void onPause() {
        commitFastForwardMultiplier();
        super.onPause();
    }

    private void configureLayoutTransparencySystem() {
        // The seekbar permit to modify this value
        layoutTransparencyLayout = findViewById(R.id.settings_layout_transparency);
        layoutTransparencyLayout.setProgress(SettingsManager.getLayoutTransparency());
        layoutTransparencyLayout.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) {
                SettingsManager.setLayoutTransparency(seekBar.getProgress());
            }

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) {
            }

            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                String text = (layoutTransparencyLayout.getProgress() * 100 / 255) + "%";
                layoutTransparencyTextView.setText(text);
            }
        });

        // The textview display the current transparency value
        layoutTransparencyTextView = findViewById(R.id.settings_layout_transparency_text_view);
        String text = (layoutTransparencyLayout.getProgress() * 100 / 255) + "%";
        layoutTransparencyTextView.setText(text);
    }

    public void configureLayoutSizeSystem() {
        // Checkbox : Ignore the predefined layout size
        CheckBox ignoreLayoutSizeCheckbox = findViewById(R.id.settings_ignore_layout_size);
        ignoreLayoutSizeCheckbox.setChecked(SettingsManager.isIgnoreLayoutSizePreferencesEnabled());
        ignoreLayoutSizeCheckbox.setOnClickListener(v -> {
            CheckBox b = (CheckBox) v;
            SettingsManager.setIgnoreLayoutSizePreferencesEnabled(b.isChecked());

            // Update UI
            layoutSizeSeekBar.setEnabled(b.isChecked());
            layoutSizeTextView.setEnabled(b.isChecked());
        });

        // Seekbar : modify the layout size
        layoutSizeSeekBar = findViewById(R.id.settings_layout_size);
        layoutSizeSeekBar.setProgress(SettingsManager.getLayoutSize());
        layoutSizeSeekBar.setEnabled(SettingsManager.isIgnoreLayoutSizePreferencesEnabled());
        layoutSizeSeekBar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {

            @Override
            public void onStopTrackingTouch(SeekBar seekBar) {
                SettingsManager.setLayoutSize(seekBar.getProgress());
            }

            @Override
            public void onStartTrackingTouch(SeekBar seekBar) {
            }

            @Override
            public void onProgressChanged(SeekBar seekBar, int progress, boolean fromUser) {
                String text = layoutSizeSeekBar.getProgress() + "%";
                layoutSizeTextView.setText(text);
            }
        });

        // Textview : display the current transparency value
        layoutSizeTextView = findViewById(R.id.settings_input_size_text_view);
        String text = layoutSizeSeekBar.getProgress() + "%";
        layoutSizeTextView.setText(text);
        layoutSizeTextView.setEnabled(ignoreLayoutSizeCheckbox.isChecked());
    }

    /**
     * Edit an InputLayout by opening the ButtonMapping activity
     */
    private void editInputLayout(InputLayout.Orientation orientation) {
        Intent intent = new Intent(this, org.easyrpg.player.button_mapping.ButtonMappingActivity.class);
        if (orientation == InputLayout.Orientation.ORIENTATION_HORIZONTAL) {
            intent.putExtra(ButtonMappingActivity.TAG_ORIENTATION, ButtonMappingActivity.TAG_ORIENTATION_VALUE_HORIZONTAL);
        } else {
            intent.putExtra(ButtonMappingActivity.TAG_ORIENTATION, ButtonMappingActivity.TAG_ORIENTATION_VALUE_VERTICAL);
        }
        startActivity(intent);
    }
}
